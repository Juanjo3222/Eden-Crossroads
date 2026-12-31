// SPDX-FileCopyrightText: Copyright 2026 eden-nx-linux
// SPDX-License-Identifier: GPL-3.0-or-later

// Online account for the Android frontend: sign in through the browser and sign out.
// Mirrors OnlineController::SignIn/SignOut from the desktop frontend.

#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <jni.h>

#include "common/android/android_common.h"
#include "common/online_account.h"
#include "common/settings.h"
#include "core/core.h"
#include "core/hle/service/acc/profile_manager.h"
#include "core/linksol/account.h"
#include "core/openpak/account.h"
#include "core/rustendo/account.h"
#include "jni/android_config.h"
#include "jni/native.h"
#include "web_service/online_api.h"

extern std::unique_ptr<AndroidConfig> global_config;

namespace {

Settings::OnlineNetwork Network() {
    return Settings::values.online_network.GetValue();
}

void SaveConfig() {
    if (global_config) {
        global_config->AndroidConfig::SaveAllValues();
    }
}

} // Anonymous namespace

extern "C" {

jint Java_org_yuzu_yuzu_1emu_utils_NativeOnline_network(JNIEnv*, jobject) {
    return static_cast<jint>(Network());
}

void Java_org_yuzu_yuzu_1emu_utils_NativeOnline_setNetwork(JNIEnv*, jobject, jint network) {
    if (network < 0 || network > static_cast<jint>(Settings::OnlineNetwork::LinkSol)) {
        return;
    }
    Settings::values.online_network.SetValue(static_cast<Settings::OnlineNetwork>(network));
    SaveConfig();
}

jstring Java_org_yuzu_yuzu_1emu_utils_NativeOnline_signInWithPassword(JNIEnv* env, jobject,
                                                                      jstring login,
                                                                      jstring password) {
    const std::string name = Common::Android::GetJString(env, login);
    std::string secret = Common::Android::GetJString(env, password);
    std::string error = "This network does not sign in with a password.";
    if (Network() == Settings::OnlineNetwork::OpenPak) {
        error = OpenPak::Account::SignIn(name, secret);
    } else if (Network() == Settings::OnlineNetwork::LinkSol) {
        error = LinkSol::Account::SignIn(name, secret);
    }
    secret.assign(secret.size(), '\0');
    return Common::Android::ToJString(env, error);
}

jstring Java_org_yuzu_yuzu_1emu_utils_NativeOnline_username(JNIEnv* env, jobject) {
    // A sign-in kept without a name still has to read as signed in.
    const auto named = [env](const std::string& name, const char* fallback) {
        return Common::Android::ToJString(env, name.empty() ? std::string{fallback} : name);
    };
    switch (Network()) {
    case Settings::OnlineNetwork::OpenPak:
        return OpenPak::Account::SignedIn() ? named(OpenPak::Account::DisplayName(), "OpenPak")
                                            : Common::Android::ToJString(env, "");
    case Settings::OnlineNetwork::Rustendo:
        return Rustendo::Account::SignedIn() ? named(Rustendo::Account::DisplayName(), "Rustendo")
                                             : Common::Android::ToJString(env, "");
    case Settings::OnlineNetwork::LinkSol:
        return LinkSol::Account::SignedIn() ? named(LinkSol::Account::DisplayName(), "LinkSol")
                                            : Common::Android::ToJString(env, "");
    case Settings::OnlineNetwork::Off:
        return Common::Android::ToJString(env, "");
    default:
        break;
    }
    if (!Common::OnlineAccount::IsLinked()) {
        return Common::Android::ToJString(env, "");
    }
    return Common::Android::ToJString(env, Common::OnlineAccount::GetUsername());
}

// Blocking. The account picture as an encoded image, or an empty array when there is none.
jbyteArray Java_org_yuzu_yuzu_1emu_utils_NativeOnline_avatar(JNIEnv* env, jobject) {
    std::vector<u8> image;
    if (Network() == Settings::OnlineNetwork::Pando && Common::OnlineAccount::IsLinked()) {
        const auto me = WebService::OnlineApi::GetMe();
        if (me.ok && me.avatar_version > 0) {
            image = WebService::OnlineApi::GetAvatar(me.pid, me.avatar_version);
        }
    }
    const auto size = static_cast<jsize>(image.size());
    jbyteArray array = env->NewByteArray(size);
    if (array && size > 0) {
        env->SetByteArrayRegion(array, 0, size, reinterpret_cast<const jbyte*>(image.data()));
    }
    return array;
}

// Blocks until the browser flow ends (up to five minutes). Returns "" on success.
jstring Java_org_yuzu_yuzu_1emu_utils_NativeOnline_signIn(JNIEnv* env, jobject,
                                                          jboolean create_account,
                                                          jobject opener) {
    const jclass opener_class = env->GetObjectClass(opener);
    const jmethodID open = env->GetMethodID(opener_class, "open", "(Ljava/lang/String;)V");
    // SignInWithBrowser calls this on the current thread, so env stays valid.
    const auto open_url = [&](const std::string& url) {
        env->CallVoidMethod(opener, open, Common::Android::ToJString(env, url));
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
    };

    if (Network() == Settings::OnlineNetwork::Rustendo) {
        return Common::Android::ToJString(env, Rustendo::Account::SignIn(open_url, {}));
    }

    const auto result = WebService::OnlineApi::SignInWithBrowser(open_url, create_account);
    if (!result.ok) {
        return Common::Android::ToJString(env, result.error);
    }

    Common::OnlineAccount::Save(result.pid, result.username, result.friend_code, result.token);
    auto& profiles = EmulationSession::GetInstance().System().GetProfileManager();
    bool changed = false;
    if (!profiles.EnsureOnlineProfile(/*make_active=*/true, &changed).IsInvalid() && changed) {
        profiles.WriteUserSaveFile();
    }
    Settings::values.enable_online.SetValue(true);
    SaveConfig();
    return Common::Android::ToJString(env, "");
}

void Java_org_yuzu_yuzu_1emu_utils_NativeOnline_signOut(JNIEnv*, jobject) {
    // These two only tell the website; off the UI thread.
    if (Network() == Settings::OnlineNetwork::OpenPak) {
        OpenPak::Account::SignOut();
        return;
    }
    if (Network() == Settings::OnlineNetwork::Rustendo) {
        Rustendo::Account::SignOut();
        return;
    }
    if (Network() == Settings::OnlineNetwork::LinkSol) {
        LinkSol::Account::SignOut();
        return;
    }
    const std::string token = Common::OnlineAccount::GetToken();
    std::thread{[token] { WebService::OnlineApi::RevokeSession(token); }}.detach();
    Common::OnlineAccount::Clear();
    Settings::values.enable_online.SetValue(false);
    SaveConfig();
}

} // extern "C"

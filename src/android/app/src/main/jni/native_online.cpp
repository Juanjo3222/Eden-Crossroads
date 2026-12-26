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
#include "jni/android_config.h"
#include "jni/native.h"
#include "web_service/online_api.h"

extern std::unique_ptr<AndroidConfig> global_config;

extern "C" {

jstring Java_org_yuzu_yuzu_1emu_utils_NativeOnline_username(JNIEnv* env, jobject) {
    if (!Common::OnlineAccount::IsLinked()) {
        return Common::Android::ToJString(env, "");
    }
    return Common::Android::ToJString(env, Common::OnlineAccount::GetUsername());
}

// Blocking. The account picture as an encoded image, or an empty array when there is none.
jbyteArray Java_org_yuzu_yuzu_1emu_utils_NativeOnline_avatar(JNIEnv* env, jobject) {
    std::vector<u8> image;
    if (Common::OnlineAccount::IsLinked()) {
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
    if (global_config) {
        global_config->AndroidConfig::SaveAllValues();
    }
    return Common::Android::ToJString(env, "");
}

void Java_org_yuzu_yuzu_1emu_utils_NativeOnline_signOut(JNIEnv*, jobject) {
    const std::string token = Common::OnlineAccount::GetToken();
    std::thread{[token] { WebService::OnlineApi::RevokeSession(token); }}.detach();
    Common::OnlineAccount::Clear();
    Settings::values.enable_online.SetValue(false);
    if (global_config) {
        global_config->AndroidConfig::SaveAllValues();
    }
}

} // extern "C"

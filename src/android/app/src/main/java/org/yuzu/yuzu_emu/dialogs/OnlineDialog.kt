// SPDX-FileCopyrightText: Copyright 2026 eden-nx-linux
// SPDX-License-Identifier: GPL-3.0-or-later

package org.yuzu.yuzu_emu.dialogs

import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.Intent
import android.net.Uri
import android.widget.Toast
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.concurrent.thread
import org.yuzu.yuzu_emu.R
import org.yuzu.yuzu_emu.utils.NativeOnline
import org.yuzu.yuzu_emu.utils.OnlineProfile

object OnlineDialog {
    private val signingIn = AtomicBoolean(false)

    fun show(activity: Activity) {
        val name = NativeOnline.username()
        val builder = MaterialAlertDialogBuilder(activity)
            .setTitle(R.string.online_account)
            .setNegativeButton(android.R.string.cancel, null)
        if (name.isEmpty()) {
            builder.setMessage(R.string.online_signed_out)
                .setPositiveButton(R.string.online_sign_in) { _, _ -> signIn(activity, false) }
                .setNeutralButton(R.string.online_create_account) { _, _ -> signIn(activity, true) }
        } else {
            builder.setMessage(activity.getString(R.string.online_signed_in_as, name))
                .setPositiveButton(R.string.online_sign_out) { _, _ ->
                    NativeOnline.signOut()
                    OnlineProfile.refresh()
                }
        }
        builder.show()
    }

    private fun signIn(activity: Activity, createAccount: Boolean) {
        if (!signingIn.compareAndSet(false, true)) {
            toast(activity, activity.getString(R.string.online_sign_in_pending))
            return
        }
        thread {
            val error = NativeOnline.signIn(createAccount) { url ->
                activity.runOnUiThread {
                    try {
                        activity.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)))
                    } catch (_: ActivityNotFoundException) {
                        toast(activity, activity.getString(R.string.online_no_browser))
                    }
                }
            }
            signingIn.set(false)
            activity.runOnUiThread {
                OnlineProfile.refresh()
                toast(activity, error.ifEmpty { activity.getString(R.string.online_sign_in_ok) })
            }
        }
    }

    private fun toast(activity: Activity, text: String) {
        Toast.makeText(activity.applicationContext, text, Toast.LENGTH_LONG).show()
    }
}

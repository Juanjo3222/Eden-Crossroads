// SPDX-FileCopyrightText: Copyright 2026 eden-nx-linux
// SPDX-License-Identifier: GPL-3.0-or-later

package org.yuzu.yuzu_emu.dialogs

import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.Intent
import android.net.Uri
import android.text.InputType
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.Toast
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.progressindicator.LinearProgressIndicator
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.concurrent.thread
import org.yuzu.yuzu_emu.R
import org.yuzu.yuzu_emu.utils.NativeOnline
import org.yuzu.yuzu_emu.utils.OnlineProfile

object OnlineDialog {
    private val signingIn = AtomicBoolean(false)

    // Index is the value of Settings::OnlineNetwork.
    private val networks = arrayOf("Off", "Pando", "OpenPak", "Rustendo", "LinkSol")

    fun show(activity: Activity) {
        val network = NativeOnline.network()
        val name = NativeOnline.username()
        val builder = MaterialAlertDialogBuilder(activity)
            .setTitle(activity.getString(R.string.online_account_on, networks[network]))
            .setNeutralButton(R.string.online_network) { _, _ -> chooseNetwork(activity) }
        when {
            network == NativeOnline.OFF ->
                builder.setMessage(R.string.online_off)
                    .setNegativeButton(android.R.string.cancel, null)

            name.isNotEmpty() ->
                builder.setMessage(activity.getString(R.string.online_signed_in_as, name))
                    .setPositiveButton(R.string.online_sign_out) { _, _ -> signOut(activity) }
                    .setNegativeButton(android.R.string.cancel, null)

            network == NativeOnline.PANDO ->
                builder.setMessage(R.string.online_signed_out)
                    .setPositiveButton(R.string.online_sign_in) { _, _ -> signIn(activity) { browser(activity, false) } }
                    .setNegativeButton(R.string.online_create_account) { _, _ -> signIn(activity) { browser(activity, true) } }

            network == NativeOnline.RUSTENDO ->
                builder.setMessage(R.string.online_signed_out)
                    .setPositiveButton(R.string.online_sign_in) { _, _ -> signIn(activity) { browser(activity, false) } }
                    .setNegativeButton(android.R.string.cancel, null)

            else ->
                builder.setMessage(R.string.online_password_network)
                    .setPositiveButton(R.string.online_sign_in) { _, _ -> askPassword(activity, network) }
                    .setNegativeButton(android.R.string.cancel, null)
        }
        builder.show()
    }

    private fun chooseNetwork(activity: Activity) {
        MaterialAlertDialogBuilder(activity)
            .setTitle(R.string.online_network)
            .setSingleChoiceItems(networks, NativeOnline.network()) { dialog, which ->
                NativeOnline.setNetwork(which)
                OnlineProfile.refresh()
                dialog.dismiss()
                show(activity)
            }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    private fun askPassword(activity: Activity, network: Int) {
        val login = EditText(activity).apply {
            hint = activity.getString(
                if (network == NativeOnline.OPENPAK) R.string.online_email else R.string.online_login
            )
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS
        }
        val password = EditText(activity).apply {
            hint = activity.getString(R.string.online_password)
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD
        }
        val padding = (20 * activity.resources.displayMetrics.density).toInt()
        val fields = LinearLayout(activity).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(padding, 0, padding, 0)
            addView(login)
            addView(password)
        }
        MaterialAlertDialogBuilder(activity)
            .setTitle(activity.getString(R.string.online_account_on, networks[network]))
            .setView(fields)
            .setPositiveButton(R.string.online_sign_in) { _, _ ->
                val name = login.text.toString().trim()
                val secret = password.text.toString()
                password.text.clear()
                signIn(activity) { NativeOnline.signInWithPassword(name, secret) }
            }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    private fun browser(activity: Activity, createAccount: Boolean): String =
        NativeOnline.signIn(createAccount) { url ->
            activity.runOnUiThread {
                try {
                    activity.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)))
                } catch (_: ActivityNotFoundException) {
                    toast(activity, activity.getString(R.string.online_no_browser))
                }
            }
        }

    private fun signIn(activity: Activity, attempt: () -> String) {
        if (!signingIn.compareAndSet(false, true)) {
            toast(activity, activity.getString(R.string.online_sign_in_pending))
            return
        }
        val bar = LinearProgressIndicator(activity).apply { isIndeterminate = true }
        val padding = (24 * activity.resources.displayMetrics.density).toInt()
        val holder = LinearLayout(activity).apply {
            setPadding(padding, padding / 2, padding, padding / 2)
            addView(bar, LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
            ))
        }
        // Back hides it (a browser sign-in can be abandoned); the attempt goes on.
        val progress = MaterialAlertDialogBuilder(activity)
            .setTitle(R.string.online_signing_in)
            .setView(holder)
            .show()
        thread {
            val error = attempt()
            signingIn.set(false)
            activity.runOnUiThread {
                if (!activity.isFinishing && !activity.isDestroyed) {
                    progress.dismiss()
                }
                OnlineProfile.refresh()
                toast(activity, error.ifEmpty { activity.getString(R.string.online_sign_in_ok) })
            }
        }
    }

    private fun signOut(activity: Activity) {
        thread {
            NativeOnline.signOut()
            activity.runOnUiThread { OnlineProfile.refresh() }
        }
    }

    private fun toast(activity: Activity, text: String) {
        Toast.makeText(activity.applicationContext, text, Toast.LENGTH_LONG).show()
    }
}

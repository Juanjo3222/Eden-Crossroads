// SPDX-FileCopyrightText: Copyright 2026 eden-nx-linux
// SPDX-License-Identifier: GPL-3.0-or-later

package org.yuzu.yuzu_emu.utils

object NativeOnline {
    fun interface UrlOpener {
        fun open(url: String)
    }

    // Values of Settings::OnlineNetwork.
    const val OFF = 0
    const val PANDO = 1
    const val OPENPAK = 2
    const val RUSTENDO = 3
    const val LINKSOL = 4

    external fun network(): Int

    external fun setNetwork(network: Int)

    /** Blocking. OpenPak and LinkSol only. Returns "" on success, otherwise the error to show. */
    external fun signInWithPassword(login: String, password: String): String

    /** Name of the account on the selected network, or "" when signed out. */
    external fun username(): String

    /** Blocking. Returns "" on success, otherwise the error to show. */
    external fun signIn(createAccount: Boolean, opener: UrlOpener): String

    external fun signOut()

    /** Blocking. Encoded image of the account picture, empty when there is none. */
    external fun avatar(): ByteArray
}

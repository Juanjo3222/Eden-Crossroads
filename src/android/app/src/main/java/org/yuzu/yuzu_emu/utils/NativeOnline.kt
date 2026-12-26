// SPDX-FileCopyrightText: Copyright 2026 eden-nx-linux
// SPDX-License-Identifier: GPL-3.0-or-later

package org.yuzu.yuzu_emu.utils

object NativeOnline {
    fun interface UrlOpener {
        fun open(url: String)
    }

    /** Name of the signed-in account, or "" when signed out. */
    external fun username(): String

    /** Blocking. Returns "" on success, otherwise the error to show. */
    external fun signIn(createAccount: Boolean, opener: UrlOpener): String

    external fun signOut()

    /** Blocking. Encoded image of the account picture, empty when there is none. */
    external fun avatar(): ByteArray
}

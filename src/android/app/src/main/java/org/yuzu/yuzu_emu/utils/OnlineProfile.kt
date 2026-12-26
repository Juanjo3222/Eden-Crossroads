// SPDX-FileCopyrightText: Copyright 2026 eden-nx-linux
// SPDX-License-Identifier: GPL-3.0-or-later

package org.yuzu.yuzu_emu.utils

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import kotlin.concurrent.thread
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow

/** Name and picture of the signed-in account, for the home card. */
object OnlineProfile {
    private val _name = MutableStateFlow("")
    val name: StateFlow<String> = _name

    private val _picture = MutableStateFlow<Bitmap?>(null)
    val picture: StateFlow<Bitmap?> = _picture

    fun refresh() {
        val username = NativeOnline.username()
        if (username != _name.value) {
            _picture.value = null
        }
        _name.value = username
        if (username.isEmpty()) {
            return
        }
        thread {
            val bytes = NativeOnline.avatar()
            val bitmap = BitmapFactory.decodeByteArray(bytes, 0, bytes.size)
            // The account may have changed while the picture was downloading.
            if (bitmap != null && NativeOnline.username() == username) {
                _picture.value = bitmap
            }
        }
    }
}

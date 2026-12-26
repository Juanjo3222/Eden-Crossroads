// SPDX-FileCopyrightText: Copyright 2025 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

// SPDX-FileCopyrightText: 2023 yuzu Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

package org.yuzu.yuzu_emu.adapters

import android.content.res.ColorStateList
import android.graphics.Bitmap
import android.view.LayoutInflater
import android.view.ViewGroup
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.res.ResourcesCompat
import androidx.core.graphics.drawable.RoundedBitmapDrawableFactory
import androidx.core.view.updateLayoutParams
import androidx.lifecycle.LifecycleOwner
import com.google.android.material.color.MaterialColors
import org.yuzu.yuzu_emu.databinding.CardHomeOptionBinding
import org.yuzu.yuzu_emu.fragments.MessageDialogFragment
import org.yuzu.yuzu_emu.model.HomeSetting
import org.yuzu.yuzu_emu.utils.ViewUtils.marquee
import org.yuzu.yuzu_emu.utils.ViewUtils.setVisible
import org.yuzu.yuzu_emu.utils.collect
import org.yuzu.yuzu_emu.viewholder.AbstractViewHolder

class HomeSettingAdapter(
    private val activity: AppCompatActivity,
    private val viewLifecycle: LifecycleOwner,
    options: List<HomeSetting>
) : AbstractListAdapter<HomeSetting, HomeSettingAdapter.HomeOptionViewHolder>(options) {
    override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): HomeOptionViewHolder {
        CardHomeOptionBinding.inflate(LayoutInflater.from(parent.context), parent, false)
            .also { return HomeOptionViewHolder(it) }
    }

    inner class HomeOptionViewHolder(val binding: CardHomeOptionBinding) :
        AbstractViewHolder<HomeSetting>(binding) {
        override fun bind(model: HomeSetting) {
            binding.optionTitle.text = activity.resources.getString(model.titleId)
            binding.optionDescription.text = activity.resources.getString(model.descriptionId)
            binding.optionIcon.setImageDrawable(
                ResourcesCompat.getDrawable(
                    activity.resources,
                    model.iconId,
                    activity.theme
                )
            )

            if (!model.isEnabled.invoke()) {
                binding.optionTitle.alpha = 0.5f
                binding.optionDescription.alpha = 0.5f
                binding.optionIcon.alpha = 0.5f
            }

            resetIconStyle()
            model.liveTitle?.collect(viewLifecycle) { title ->
                binding.optionTitle.text =
                    title.ifEmpty { activity.resources.getString(model.titleId) }
                val description = if (title.isNotEmpty() && model.liveDescriptionId != 0) {
                    model.liveDescriptionId
                } else {
                    model.descriptionId
                }
                binding.optionDescription.text = activity.resources.getString(description)
            }
            model.picture?.collect(viewLifecycle) { updatePicture(model, it) }

            model.details.collect(viewLifecycle) { updateOptionDetails(it) }
            binding.optionDetail.marquee()

            binding.root.setOnClickListener { onClick(model) }
        }

        private fun resetIconStyle() {
            setIconSize(24)
            binding.optionIcon.imageTintList = ColorStateList.valueOf(
                MaterialColors.getColor(
                    binding.optionIcon,
                    com.google.android.material.R.attr.colorPrimary
                )
            )
        }

        private fun setIconSize(dp: Int) {
            val pixels = (dp * activity.resources.displayMetrics.density).toInt()
            binding.optionIcon.updateLayoutParams {
                width = pixels
                height = pixels
            }
        }

        private fun updatePicture(model: HomeSetting, picture: Bitmap?) {
            if (picture == null) {
                resetIconStyle()
                binding.optionIcon.setImageDrawable(
                    ResourcesCompat.getDrawable(activity.resources, model.iconId, activity.theme)
                )
                return
            }
            setIconSize(40)
            binding.optionIcon.imageTintList = null
            binding.optionIcon.setImageDrawable(
                RoundedBitmapDrawableFactory.create(activity.resources, picture)
                    .apply { isCircular = true }
            )
        }

        private fun onClick(model: HomeSetting) {
            if (model.isEnabled.invoke()) {
                model.onClick.invoke()
            } else {
                MessageDialogFragment.newInstance(
                    activity,
                    titleId = model.disabledTitleId,
                    descriptionId = model.disabledMessageId
                ).show(activity.supportFragmentManager, MessageDialogFragment.TAG)
            }
        }

        private fun updateOptionDetails(detailString: String) {
            if (detailString.isNotEmpty()) {
                binding.optionDetail.text = detailString
                binding.optionDetail.setVisible(true)
            }
        }
    }
}

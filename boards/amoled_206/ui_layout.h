#pragma once

#include <Arduino.h>

namespace amoled_ui {
namespace layout {

constexpr int16_t kStatusBarHeight = 24;
constexpr int16_t kContentTop = 25;
constexpr int16_t kSafeMargin = 10;
constexpr int16_t kFooterY = 260;
constexpr int16_t kFooterTextY = 276;

constexpr int kHomeItemCount = 4;
constexpr int16_t kHomeBaseSlotX[kHomeItemCount] = {34, 92, 150, 208};
constexpr int16_t kHomeCenterX = 120;
constexpr int16_t kHomeCenterY = 82;
constexpr int16_t kHomeSlotStepX = 58;
constexpr int16_t kHomeButtonY = 54;
constexpr int16_t kHomeButtonW = 44;
constexpr int16_t kHomeButtonH = 56;
constexpr int16_t kHomeFocusedButtonW = 52;
constexpr int16_t kHomeFocusedButtonH = 62;
constexpr int16_t kHomeTapTop = 48;
constexpr int16_t kHomeTapBottom = 116;
constexpr int16_t kHomeEnterTop = 128;
constexpr int16_t kHomeEnterBottom = 210;

constexpr int kSettingsItemCount = 5;
constexpr int16_t kSettingsBaseSlotY[kSettingsItemCount] = {54, 94, 134, 174, 214};
constexpr int16_t kSettingsIconX = 34;
constexpr int16_t kSettingsCenterY = 134;
constexpr int16_t kSettingsSlotStepY = 40;
constexpr int16_t kSettingsButtonX = 12;
constexpr int16_t kSettingsButtonW = 44;
constexpr int16_t kSettingsButtonH = 34;
constexpr int16_t kSettingsFocusedButtonW = 50;
constexpr int16_t kSettingsFocusedButtonH = 38;
constexpr int16_t kSettingsTapIconMaxX = 64;
constexpr int16_t kSettingsTapTop = 34;
constexpr int16_t kSettingsTapBottom = 234;
constexpr int16_t kSettingsActionX = 68;
constexpr int16_t kSettingsActionTop = 54;
constexpr int16_t kSettingsActionBottom = 190;

}  // namespace layout
}  // namespace amoled_ui

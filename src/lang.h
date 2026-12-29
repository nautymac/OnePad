// OnePad - user interface language (Korean / English): tray menu, message boxes and the comments in onepad.ini.
// Log messages stay English in both.
#pragma once
#include "common.h"

namespace onepad {

enum class Lang { Ko, En };
inline Lang& UiLang() { static Lang l = Lang::En; return l; }

// [general] language: auto = Windows display language (Korean -> Korean, anything else -> English) | en | ko
inline void SetUiLang(const std::string& setting) {
    if (setting == "ko") UiLang() = Lang::Ko;
    else if (setting == "en") UiLang() = Lang::En;
    else UiLang() = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_KOREAN ? Lang::Ko : Lang::En;
}

// Both texts live side by side at the place they are used, so neither can be forgotten when one changes.
inline const wchar_t* Tr(const wchar_t* ko, const wchar_t* en) { return UiLang() == Lang::Ko ? ko : en; }
inline const char* Tr(const char* ko, const char* en) { return UiLang() == Lang::Ko ? ko : en; }

} // namespace onepad

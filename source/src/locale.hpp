#pragma once
constexpr const wchar_t* tr(const wchar_t* ko, const wchar_t* en) {
#ifdef AMBAR_EN
    (void)ko;
    return en;
#else
    (void)en;
    return ko;
#endif
}

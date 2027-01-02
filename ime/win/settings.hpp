#pragma once
#include "tsf.hpp"
#include "review.hpp"
namespace seam::win {
inline constexpr wchar_t Preferences[]=L"Software\\Seam\\InputMethod";
inline constexpr wchar_t NamePath[]=L"Software\\Seam\\InputMethod\\Names";
bool preference(const wchar_t* name,bool fallback=true);
bool storePreference(const wchar_t* name,bool value);
Names loadNames(const Dictionary& d);
bool storeName(const Dictionary&,const SavedName&,bool remember);
}

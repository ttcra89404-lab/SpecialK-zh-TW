#pragma once

// [zh-TW] 繁體中文化輔助函式

#include <ctime>
#include <cstdio>

// 將時間格式化為 "YYYY/MM/DD HH:MM:SS"（原本使用 _ctime64，會顯示英文的星期與月份）
// 與 _ctime64 一樣回傳內部靜態緩衝區，只在 UI 執行緒中使用
static inline const char*
SK_ZhTW_FormatTime (const __time64_t* pTime)
{
  static char szTime [32] = { };
  struct tm   tm_local    = { };

  if (pTime == nullptr || _localtime64_s (&tm_local, pTime) != 0)
    return "";

  strftime (szTime, sizeof (szTime), "%Y/%m/%d %H:%M:%S", &tm_local);

  return szTime;
}

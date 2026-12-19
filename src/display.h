#pragma once

#include <windows.h>

#include <string>
#include <vector>

// つながっているディスプレイ。
struct Display {
    std::wstring id;     // 抜き差ししても変わらない名前。設定に保存する。
    std::wstring label;  // 設定画面に出す名前。
    RECT rect{};
    bool primary = false;
};

// 左にあるものから順に返す。
std::vector<Display> listDisplays();
// id のディスプレイがつながっていなければ、メインを返す。
Display findDisplay(const std::wstring& id);

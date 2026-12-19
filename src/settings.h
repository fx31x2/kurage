#pragma once

#include <string>

// ユーザーが変えられる設定。%LOCALAPPDATA%\Kurage\settings.ini に保存する。
struct Settings {
    static constexpr int kMinJellyfish = 1;
    static constexpr int kMaxJellyfish = 20;

    int jellyfishCount = 1;
    // 空ならメインのディスプレイに出す。
    std::wstring display;

    // 読めなければ初期値のまま返す。
    static Settings load();
    bool save() const;
};

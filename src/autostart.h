#pragma once

// PC起動時に自動で開く設定。Windows の「スタートアップ アプリ」に登録する。
namespace autostart {

bool isEnabled();
bool setEnabled(bool enabled);
// exe が移動されていたら、登録を今の場所に直す。
void refresh();

}  // namespace autostart

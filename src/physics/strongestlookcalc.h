#pragma once

/// @file strongestlookcalc.h
/// @brief 最強アームの見た目（手元の腕・輪・巨大拳）を、攻撃の状態と秒数から決める計算（DirectX を使わない。当たりには使わない）
/// @details クリップのコマは Maya と同じ 60fps で数える。単押しは 5.4 で全開・9 で発射・18 で終点・54 で閉じ終わる。

/// @brief 単押しの発射・終点・終わりのコマと、長押しの着地のコマ
constexpr float STRONGEST_TAP_FIRE_FRAME = 9.0f;
constexpr float STRONGEST_TAP_END_FRAME = 18.0f; ///< 単押しの拳が終点に着くコマ
constexpr float STRONGEST_TAP_CLOSE_FRAME = 43.2f; ///< 輪が閉じ始めるコマ
constexpr float STRONGEST_TAP_LAST_FRAME = 54.0f; ///< 単押しの最後のコマ
constexpr float STRONGEST_SLAM_HIT_FRAME = 30.0f; ///< 長押しの着地のコマ

/// @brief 巨大拳の中心を、輪からどれだけ出すか
/// @param frame 単押しのコマ
/// @param length 輪の中心から終点までの長さ（m）
/// @return 輪の面から拳の中心までの長さ（m。負なら輪の奥）
float StrongestLookTapExtend(float frame, float length);

/// @brief 拳の伸びに合う、巨大な腕の装甲のコマ（輪を通る間は閉じ、出てから開く）
/// @param extend 輪の面から拳の中心までの長さ（m）
/// @return 単押しのクリップのコマ
float StrongestLookArmourFrame(float extend);

/// @brief 膜に開ける、腕の断面の穴の半径
/// @param extend 輪の面から拳の中心までの長さ（輪のモデルの単位）
/// @return 半径（輪のモデルの単位。腕が通っていなければ 0）
float StrongestLookHole(float extend);

/// @brief 長押しの構えのクリップの秒（導入のあと、短い呼吸をくり返す）
/// @param seconds 構え始めてからの秒
float StrongestLookChargeTime(float seconds);

/// @brief 跳躍から着地までの、長押しのクリップのコマ
/// @param time 跳んでからの秒
/// @param landing 着地するまでの、跳んでからの秒（着地しないなら負）
/// @return 着地の瞬間にちょうど STRONGEST_SLAM_HIT_FRAME になるコマ
float StrongestLookLeapFrame(float time, float landing);

/// @brief 長押しの拳を振り下ろした割合（0：振り上げ、1：地面）
/// @param time 跳んでからの秒
/// @param landing 着地するまでの、跳んでからの秒（着地しないなら負）
float StrongestLookSwing(float time, float landing);

/// @brief 叩きつけたあと、拳が指先からほどけた割合
/// @param seconds 着地してからの秒
/// @return 0：そのまま、1：全部消えた
float StrongestLookDissolve(float seconds);

/// @brief 長押しの輪のコマ（跳ぶと開き、拳が消えたら閉じる）
/// @param landed 着地したかを設定する（true：seconds は着地からの秒、false：跳んでからの秒）
/// @param seconds 今の状態の秒
/// @return 単押しの輪のクリップのコマ（閉じ終わったら STRONGEST_TAP_LAST_FRAME）
float StrongestLookSlamPortalFrame(bool landed, float seconds);

/// @brief 当てたとき・着地したときに、装甲が一度沈んで戻る割合
/// @param seconds 当ててからの秒（負なら当てていない）
/// @param length 沈んで戻るまでの秒
/// @return 0：そのまま、1：いちばん沈んだ
float StrongestLookRecoil(float seconds, float length);

/// @brief 手の甲の光の明るさ
/// @param frame 単押しのコマ
float StrongestLookHandGlow(float frame);

/// @brief 輪の飾りの光の明るさ
/// @param frame 単押しのコマ
float StrongestLookPortalGlow(float frame);

/// @brief 撃つ直前に膜へ浮かぶ、拳の模様の濃さ
/// @param frame 単押しのコマ
float StrongestLookOmen(float frame);

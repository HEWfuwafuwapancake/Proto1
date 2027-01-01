#pragma once
#include <array>
#include <vector>

/// @brief キャラのクリップ番号（FBX の並びと同じ）
enum class SKINNED_CLIP
{
	Idle, ///< 待機
	Run, ///< 走り
	Left, ///< 左腕を前に出す
	Right, ///< 右腕を前に出す
	RunBack, ///< 後ろ走り（ファイルがなければ走りを逆に再生する）
	Jump, ///< ジャンプの上昇（ループしない。ファイルがなければ待機）
	Fall, ///< 落下（ファイルがなければ待機）
	Land, ///< 着地（ループしない。ファイルがなければ待機）
	KatanaIaiLeft, ///< 刀の居合（左手）
	KatanaIaiRight, ///< 刀の居合（右手）
	KatanaAssaultLeft, ///< 刀のアサルト（左手）
	KatanaAssaultRight, ///< 刀のアサルト（右手）
	HammerTapLeft, ///< ハンマーの叩き（左手）
	HammerTapRight, ///< ハンマーの叩き（右手）
	HammerSlamLeft, ///< ハンマーの叩きつけ（左手）
	HammerSlamRight, ///< ハンマーの叩きつけ（右手）
	GunlanceShotLeft, ///< ガンランスの射撃（左手）
	GunlanceShotRight, ///< ガンランスの射撃（右手）
	GunlanceRushLeft, ///< ガンランスの突進（左手）
	GunlanceRushRight, ///< ガンランスの突進（右手）
	KnucklePunchLeft, ///< ナックルの殴り（左手）
	KnucklePunchRight, ///< ナックルの殴り（右手）
	KnuckleRushLeft, ///< ナックルの爆速突進（左手）
	KnuckleRushRight, ///< ナックルの爆速突進（右手）
	GunlanceImpaleLeft, ///< ガンランスの突き上げと撃ち込み（左手）
	GunlanceImpaleRight, ///< ガンランスの突き上げと撃ち込み（右手）
	TentacleReachLeft, ///< 触手の伸長（左手）
	TentacleReachRight, ///< 触手の伸長（右手）
	TentacleThrowLeft, ///< 触手の投げ（左手）
	TentacleThrowRight, ///< 触手の投げ（右手）
	TentacleSpinLeft, ///< 触手の回転（左手）
	TentacleSpinRight, ///< 触手の回転（右手）
	HammerHopLeft, ///< ハンマーの空中の跳ね（左手）
	HammerHopRight, ///< ハンマーの空中の跳ね（右手）
	KnuckleAirRushLeft, ///< ナックルの空中突進（左手）
	KnuckleAirRushRight, ///< ナックルの空中突進（右手）
	KnuckleHookLeft, ///< ナックルの2段目の殴り（左手）
	KnuckleHookRight, ///< ナックルの2段目の殴り（右手）
	KnuckleUpperLeft, ///< ナックルの3段目のアッパー（左手）
	KnuckleUpperRight, ///< ナックルの3段目のアッパー（右手）
	KatanaReturnLeft, ///< 刀の2段目の斬り返し（左手）
	KatanaReturnRight, ///< 刀の2段目の斬り返し（右手）
	KatanaPierceLeft, ///< 刀の3段目の通り抜け斬り（左手）
	KatanaPierceRight, ///< 刀の3段目の通り抜け斬り（右手）
	HammerSwingALeft, ///< ハンマーの単押しの1段目（腕の側の斜め上から。左手）
	HammerSwingARight, ///< ハンマーの単押しの1段目（腕の側の斜め上から。右手）
	HammerSwingBLeft, ///< ハンマーの単押しの2段目（反対の斜め上から。左手）
	HammerSwingBRight, ///< ハンマーの単押しの2段目（反対の斜め上から。右手）
	TentacleSlamLeft, ///< 触手の2段目のたたきつけ（左手）
	TentacleSlamRight, ///< 触手の2段目のたたきつけ（右手）
	StrongTapLeft, ///< 最強アームの単押し（地上。左手）
	StrongTapRight, ///< 最強アームの単押し（地上。右手）
	StrongTapAirLeft, ///< 最強アームの単押し（空中。左手）
	StrongTapAirRight, ///< 最強アームの単押し（空中。右手）
	StrongChargeLeft, ///< 最強アームの長押しの構え（左手）
	StrongChargeRight, ///< 最強アームの長押しの構え（右手）
	StrongSlamLeft, ///< 最強アームの飛び込みと叩きつけ（左手）
	StrongSlamRight, ///< 最強アームの飛び込みと叩きつけ（右手）
	HitFlinch, ///< 吹っ飛ばされた直後ののけぞり
	HitLaunched, ///< 吹っ飛び中
	HitStun, ///< しびれ中
	HitHeld, ///< つかまれ中
	Dash, ///< 地面のダッシュ（ループしない。ファイルがなければ走り）
	AirDash, ///< 空中のダッシュ（ループしない。ファイルがなければ落下）
	SideDashLeft, ///< 左への横ダッシュ（ループしない。ファイルがなければ走り）
	SideDashRight, ///< 右への横ダッシュ（ループしない。ファイルがなければ走り）
	Victory, ///< 表彰台の勝利ポーズ
	RunnerUp, ///< 表彰台の落胆と顔上げ
	Count ///< クリップの数
};

/// @brief 武器の攻撃クリップの種類（左右の組で SKINNED_CLIP に並ぶ順）
enum class ATTACK_CLIP
{
	KatanaIai, ///< 刀の居合
	KatanaAssault, ///< 刀のアサルト（構え・空間を斬る・飛ぶ・着地）
	HammerTap, ///< ハンマーの叩き
	HammerSlam, ///< ハンマーの叩きつけ
	GunlanceShot, ///< ガンランスの射撃
	GunlanceRush, ///< ガンランスの突進
	KnucklePunch, ///< ナックルの殴り
	KnuckleRush, ///< ナックルの爆速突進
	GunlanceImpale, ///< ガンランスの突き上げと撃ち込み
	TentacleReach, ///< 触手の伸長
	TentacleThrow, ///< 触手の投げ
	TentacleSpin, ///< 触手の回転
	HammerHop, ///< ハンマーの空中の跳ね（No.284 で跳ねをなくし、今は使わない）
	KnuckleAirRush, ///< ナックルの空中突進
	KnuckleHook, ///< ナックルの2段目の殴り
	KnuckleUpper, ///< ナックルの3段目のアッパー
	KatanaReturn, ///< 刀の2段目の斬り返し
	KatanaPierce, ///< 刀の3段目の通り抜け斬り
	HammerSwingA, ///< ハンマーの単押しの1段目（腕の側の斜め上から）
	HammerSwingB, ///< ハンマーの単押しの2段目（反対の斜め上から）
	TentacleSlam, ///< 触手の2段目のたたきつけ
	StrongTap, ///< 最強アームの単押し（地上）
	StrongTapAir, ///< 最強アームの単押し（空中）
	StrongCharge, ///< 最強アームの長押しの構え
	StrongSlam, ///< 最強アームの飛び込みと叩きつけ
};

/// @brief 攻撃の種類と手から、再生するクリップを求める
/// @param kind 攻撃の種類
/// @param hand 左 0・右 1
/// @return その手のクリップ
inline SKINNED_CLIP AnimCalcAttackClip(ATTACK_CLIP kind, int hand)
{
	return static_cast<SKINNED_CLIP>(static_cast<int>(SKINNED_CLIP::KatanaIaiLeft) + static_cast<int>(kind) * 2 + hand);
}

/// @brief 武器の攻撃クリップか調べる
/// @param clip 調べるクリップ
/// @return 攻撃クリップなら true
inline bool AnimCalcIsAttackClip(SKINNED_CLIP clip)
{
	return clip >= SKINNED_CLIP::KatanaIaiLeft && clip <= SKINNED_CLIP::StrongSlamRight;
}

/// @brief アニメで使う3成分
struct ANIM_VEC3
{
	float X, Y, Z; ///< 各軸の成分
};

/// @brief 単位クォータニオン
struct ANIM_QUAT
{
	float X, Y, Z; ///< ベクトル部の各軸の成分
	float W; ///< スカラー部
};

/// @brief ノードの親に対する姿勢
struct ANIM_TRANSFORM
{
	ANIM_VEC3 Position{}; ///< 移動
	ANIM_QUAT Rotation{ 0, 0, 0, 1 }; ///< 回転
	ANIM_VEC3 Scale{ 1, 1, 1 }; ///< 拡大率
};

/// @brief キー1つの時刻と値
template<class T>
struct ANIM_KEY
{
	float Time; ///< 秒単位の時刻
	T Value; ///< キーの値
};

/// @brief ノード1つ分の時刻順のキー
struct ANIM_TRACK
{
	std::vector<ANIM_KEY<ANIM_VEC3>> Positions; ///< 移動キー
	std::vector<ANIM_KEY<ANIM_QUAT>> Rotations; ///< 回転キー
	std::vector<ANIM_KEY<ANIM_VEC3>> Scales; ///< 拡大率キー
};

/// @brief 行ベクトル用の4行4列行列
using ANIM_MATRIX = std::array<std::array<float, 4>, 4>;

/// @brief 先頭と同じ末尾キーの時刻で折り返し、ループ内の秒を求める
float AnimCalcLoopTime(float seconds, float lastFrameSeconds);

/// @brief キーの間を補間する。キーがない成分は基準の姿勢を使う
ANIM_TRANSFORM AnimCalcSample(const ANIM_TRACK& track, float time, const ANIM_TRANSFORM& bindPose);

/// @brief 切り替え開始からの秒数を 0〜1 の補間の重みに変換する
float AnimCalcBlendWeight(float elapsed, float duration);

/// @brief 移動・拡大率を線形補間し、回転を球面線形補間する
ANIM_TRANSFORM AnimCalcBlend(const ANIM_TRANSFORM& from, const ANIM_TRANSFORM& to, float weight);

/// @brief 拡大・回転・移動の順でノードの変換行列を作る
ANIM_MATRIX AnimCalcMatrix(const ANIM_TRANSFORM& pose);

/// @brief ローカル変換に親の変換を掛け、モデル空間の行列にする
ANIM_MATRIX AnimCalcCompose(const ANIM_MATRIX& local, const ANIM_MATRIX& parent);

/// @brief モデル空間の行列を、その原点を中心にモデルの上下の軸（Y）まわりで回す（上半身のねじり）
/// @param global ノードのモデル空間の行列
/// @param angle 回す角度（ラジアン。XMMatrixRotationY と同じ向き）
/// @return 回したあとのモデル空間の行列（原点の位置は変わらない）
ANIM_MATRIX AnimCalcRotateY(const ANIM_MATRIX& global, float angle);

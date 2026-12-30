#pragma once

/// @file se.h
/// @brief 効果音（assets/sounds/se）を名前で鳴らす部品
/// @details 使い方：
///          - メニューなど場所のない音を1回鳴らす：`SePlay(SE_MENU_DECIDE);`（候補が複数ある音は、鳴らすたびにランダムに1つ選ぶ）
///          - 戦闘の音を場所つきで鳴らす：`SePlayAt(SE_HAMMER_TAP, 位置, 攻撃した人, 当てられた人);`
///            （聞き手（この PC で遊ぶ人）からの距離で小さくなり、カメラの向きで左右が決まる。SeSetListeners で毎フレーム聞き手を渡す）
///          - 途中で止めたい音（溜め・振り回しなど）：メンバーに `SeVoice m_ChargeSe;` を持ち、
///            始めるときに `m_ChargeSe.PlayAt(...)`、動いたら `m_ChargeSe.MoveTo(位置)`、やめるときに `m_ChargeSe.Stop();`
///          音とファイルの対応・音量は se_catalog.inc の表で変える。
///          鳴らすだけでゲームの計算は変えない（大きさ・左右は PC ごとの聞き手で変わってよい）

#include "audio/sespatialcalc.h"

/// @brief 試合中に流す曲（マップごとに1曲）
enum BATTLE_SONG
{
	BATTLE_SONG_NONE = -1, ///< 曲を流さない
	BATTLE_SONG_POST_OFFICE, ///< スター特急便（星くず郵便局）
	BATTLE_SONG_WORKSHOP, ///< ニッパー・ファンク（放課後のプラモ机）
	BATTLE_SONG_NEON, ///< ネオン・ドリフト（ネオンビル群）
	BATTLE_SONG_COLISEUM, ///< 砂と角笛（コロシアム）
	BATTLE_SONG_COUNT ///< 曲の数（流す名前ではない）
};

/// @brief 鳴らす効果音の名前
enum SE_ID
{
#define SE_ENTRY_ROW(id, volume, count, genre) id,
#include "audio/se_catalog.inc"
#undef SE_ENTRY_ROW
	SE_COUNT ///< 効果音の数（鳴らす名前ではない）
};

/// @brief オプションで音量を分けて変えるジャンル（physics/scenecalc.h の SOUND_ITEM と同じ並び）
enum SE_VOLUME
{
	SE_VOLUME_MASTER, ///< 全体（ほかのジャンルにも掛かる）
	SE_VOLUME_MENU, ///< メニューの音（カーソル・決定・戻る）
	SE_VOLUME_BATTLE, ///< 戦闘の効果音（腕・触手）
	SE_VOLUME_BGM, ///< 曲（メニューと試合中）
	SE_VOLUME_COUNT ///< ジャンルの数（変える名前ではない）
};

/// @brief 効果音のファイルを全部読み込む（出力先の準備も行う。読めなかった音は鳴らないだけ）
void SeInitialize(void);
/// @brief 再生中の音を止め、素材と出力先を解放する。
void SeFinalize();
/// @brief 鳴り終わった再生枠を回収する。
void SeUpdate();
/// @brief オプションの音量を保ったまま出力を消音する。
void SeSetMuted(bool muted);

/// @brief ジャンルの音量の段を取得する
/// @param volume ジャンル
/// @return 段（0〜SeGetVolumeLevelCount() − 1。0 で無音）
int SeGetVolumeLevel(SE_VOLUME volume);
/// @brief 音量の段の数を取得する
/// @return 段の数
int SeGetVolumeLevelCount(void);
/// @brief 音量のはじめの段を取得する
/// @return はじめの段
int SeGetVolumeDefaultLevel(void);
/// @brief ジャンルの音量の段を設定する（範囲の外は端にそろえる。全体はすぐに、ほかのジャンルは次に鳴らす音から効く）
/// @param volume ジャンル
/// @param level 段
void SeSetVolumeLevel(SE_VOLUME volume, int level);
/// @brief ジャンルの音量を百分率で取得する（表示用）
/// @param volume ジャンル
/// @return 0〜100
int SeGetVolumePercent(SE_VOLUME volume);

/// @brief 音量に対応する高さで試聴音を鳴らす
void SePlaySlider(SE_VOLUME volume);

/// @brief 効果音を1回鳴らす（場所を使わず、真ん中で鳴らす。メニューの音など）
/// @param id 鳴らす音
/// @param volume 表の音量に掛ける倍率（1.0 で表のまま）
/// @return 鳴らした音の番号（鳴らせなかったら -1。途中で止める場合は SeVoice を使う）
int SePlay(SE_ID id, float volume = 1.0f);

/// @brief 聞き手（この PC で遊ぶ人）を設定する（試合の間、毎フレーム渡す。試合の外では 0 人にする）
/// @param listeners 聞き手の並び（スロットの小さい順。count が 0 なら nullptr でよい）
/// @param count 聞き手の数（0〜SE_LISTENER_MAX）
void SeSetListeners(const SE_LISTENER* listeners, int count);

/// @brief スロットの人がこの PC で遊ぶ人（聞き手）か
/// @param slot スロット番号
/// @return 聞き手なら true（CPU・ダミー・ほかの PC の人は false）
bool SeIsListener(int slot);

/// @brief 戦闘の効果音を、出た場所に合わせた大きさと左右で1回鳴らす
/// @param id 鳴らす音
/// @param position 音の出た場所（振り・発射はその腕、着弾・爆発は当たった場所）
/// @param slotA 音に関わる人（攻撃した人など。いなければ -1）
/// @param slotB 音に関わるもう1人（当てられた人など。いなければ -1）
/// @param volume 表の音量に掛ける倍率
/// @return 鳴らした音の番号（鳴らせなかったら -1）
int SePlayAt(SE_ID id, const VEC3& position, int slotA, int slotB = -1, float volume = 1.0f);

/// @brief 途中で止めたい効果音を1つ受け持つ（溜め・振り回しなど。腕のメンバーに持つ）
class SeVoice
{
public:
	/// @brief 背景専用の枠で環境音を繰り返し再生する。
	void PlayAmbient(SE_ID id);
	/// @brief 前の音を止めてから、効果音を鳴らす
	/// @param id 鳴らす音
	/// @param volume 表の音量に掛ける倍率
	void Play(SE_ID id, float volume = 1.0f);
	/// @brief 鳴っていなければ鳴らす（毎フレーム呼んでも重ならない。鳴り終わったらもう一度鳴らす）
	/// @param id 鳴らす音
	/// @param volume 表の音量に掛ける倍率
	void Keep(SE_ID id, float volume = 1.0f);
	/// @brief 前の音を止めてから、場所つきで鳴らす（SePlayAt と同じ大きさと左右）
	/// @param id 鳴らす音
	/// @param position 音の出た場所
	/// @param slotA 音に関わる人（いなければ -1）
	/// @param volume 表の音量に掛ける倍率
	void PlayAt(SE_ID id, const VEC3& position, int slotA, float volume = 1.0f);
	/// @brief 鳴っていなければ場所つきで鳴らし、鳴っていれば場所だけ動かす（毎フレーム呼んでよい）
	/// @param id 鳴らす音
	/// @param position 音の出た場所
	/// @param slotA 音に関わる人（いなければ -1）
	/// @param volume 表の音量に掛ける倍率
	void KeepAt(SE_ID id, const VEC3& position, int slotA, float volume = 1.0f);
	/// @brief 鳴らしている音の場所を動かす（大きさと左右を今の聞き手で決め直す。場所なしで鳴らした音は変えない）
	/// @param position 音の出た場所
	void MoveTo(const VEC3& position);
	/// @brief 鳴らしている音を止める（鳴っていなければ何もしない）
	void Stop(void);
	/// @brief 鳴らしている音がまだ鳴っているか
	/// @return 鳴っていれば true
	bool IsPlaying(void) const;

private:
	int m_Voice = -1; // 再生番号（鳴らしていなければ -1）
	bool m_Spatial = false; // 場所つきで鳴らしたか
	float m_Volume = 1.0f; // 表の音量と倍率を掛けた大きさ（場所で決まる倍率を掛ける前）
	int m_SlotA = -1; // 音に関わる人
};

/// @brief 試合中の曲を頭から繰り返して流す（前の曲は止める。場外などの効果音より小さく流す）
/// @param song 流す曲（BATTLE_SONG_NONE なら止めるだけ）
void SePlayBattleSong(BATTLE_SONG song);
/// @brief 試合中の曲を止める（流れていなければ何もしない）
void SeStopBattleSong(void);

/// @brief タイトルの曲を、試合のほかの画面でずっと続けて流す（毎フレーム呼ぶ。画面が替わっても頭に戻さない）
/// @param title タイトルの画面か（true：入ったときにロゴの音を鳴らす、false：鳴らさない）
/// @param menu 曲を流す画面か（true：始める・続ける、false：止める）
/// @param victory 曲を始めるときに勝利の曲から入るか（true：勝利の曲を1回流してからタイトルの曲へ続ける、false：タイトルの曲から）
void SeUpdateTitle(bool title, bool menu, bool victory);
#ifdef _DEBUG
/// @brief 試聴候補を移動して再生する（0 は選択中を再生）
void SePreview(int offset);
/// @brief 試聴中のファイル名と番号
const char* SePreviewLabel();
/// @brief 試聴を止める
void SeStopPreview();
#endif

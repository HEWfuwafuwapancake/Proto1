#pragma once

/// @file se.h
/// @brief 効果音（assets/sounds/se）を名前で鳴らす部品
/// @details 使い方：
///          - メニューなど場所のない音を1回鳴らす：`SePlay(SE_MENU_DECIDE);`（候補が複数ある音は、鳴らすたびにランダムに1つ選ぶ）
///          - 戦闘の音を場所つきで鳴らす：`SePlayAt(SE_HAMMER_TAP, 位置, 攻撃した人, 当てられた人);`
///            （聞き手（この PC で遊ぶ人）からの距離で小さくなり、カメラの向きで左右が決まる。SeSetListeners で毎フレーム聞き手を渡す）
///          - 途中で止めたい音（溜め・振り回しなど）：メンバーに `SeVoice m_ChargeSe;` を持ち、
///            始めるときに `m_ChargeSe.PlayAt(...)`、動いたら `m_ChargeSe.MoveTo(位置)`、やめるときに `m_ChargeSe.Stop();`
///          音とファイルの対応・音量は se.cpp の「調整用の値」の表で変える。
///          鳴らすだけでゲームの計算は変えない（大きさ・左右は PC ごとの聞き手で変わってよい）

#include "audio/sespatialcalc.h"

/// @brief 鳴らす効果音の名前
enum SE_ID
{
	// 選択画面
	SE_MENU_CURSOR, ///< カーソル・選んでいる値が動いた
	SE_MENU_DECIDE, ///< 決定して次の画面へ進んだ・準備OKにした
	SE_MENU_BACK, ///< 戻った・準備OKを取り消した

	// 腕の共通
	SE_ARM_BREAK, ///< 腕が壊れた（耐久が尽きた）
	SE_ARM_HOLD, ///< 長押しでためはじめた
	SE_ARM_GUARD, ///< 攻撃を防がれた（刀のワープ中の相手に最強アームが当たったときなど）

	// 触手
	SE_TENTACLE_EXTEND, ///< 伸ばした
	SE_TENTACLE_SWING, ///< つかんだ相手を振り回した
	SE_TENTACLE_SWING_HIT, ///< 振り回した相手がほかの相手に当たった
	SE_TENTACLE_SLAM, ///< つかんだ相手を叩きつけた

	// ハンマー
	SE_HAMMER_TAP, ///< 単押しで叩いた
	SE_HAMMER_HOLD, ///< 長押しで衝撃波を出した

	// ナックル
	SE_KNUCKLE_TAP, ///< 単押しのパンチが当たった（3つからランダム）
	SE_KNUCKLE_MISS, ///< 単押しのパンチが空振りした
	SE_KNUCKLE_HOLD, ///< 長押しの突進を出した

	// 刀
	SE_KATANA_HIT, ///< 単押しの居合が当たった
	SE_KATANA_HIT2, ///< 刀のヒット音の2つ目（現在は槍の単押しが当たったときの仮音）
	SE_KATANA_MISS, ///< 単押しの居合が空振りした
	SE_KATANA_DASH, ///< 長押しで移動した

	// レーザー
	SE_LASER_SHOT, ///< 単押しで撃った
	SE_LASER_CHARGE, ///< 長押しで溜めている（途中で止める）
	SE_LASER_CANNON, ///< 長押しで撃った

	// 槍
	SE_SPEAR_THROW, ///< 槍投げの素材（突き・急降下の仮の風切り音）
	SE_SPEAR_STAB, ///< 刺さった（当たった）
	SE_SPEAR_PULL, ///< 槍ヒット時移動の素材（跳躍の踏み切りの仮音）

	// モーニングスター
	SE_FLAIL_SPIN, ///< 振り回している（途中で止める）
	SE_FLAIL_HIT, ///< 当たった
	SE_FLAIL_CHAIN, ///< 鎖を伸ばして投げた

	// ミサイル
	SE_MISSILE_LOCK, ///< ロックオンした
	SE_MISSILE_FIRE, ///< 撃った
	SE_MISSILE_EXPLODE, ///< 爆発した

	// 仮の効果音（Kenney と OpenGameArt の CC0 素材。assets/sounds/se/仮_Kenney/・仮_OpenGameArt/）
	SE_MENU_GAME_START, ///< タイトルで GAME START を押した
	SE_MENU_JOIN, ///< キャラ選択に参加した
	SE_MENU_ALL_READY, ///< 全員が準備OKになった
	SE_MENU_MAP_DECIDED, ///< マップを決めて試合へ進んだ
	SE_MENU_CHARACTER, ///< キャラを切り替えた
	SE_MENU_MAP, ///< マップを切り替えた
	SE_MENU_PAUSE_OPEN, ///< 試合中のメニューを開いた
	SE_MENU_PAUSE_CLOSE, ///< 試合中のメニューを閉じた
	SE_MENU_EDGE, ///< 値が端まで来て、それ以上動かない
	SE_MENU_SAVED, ///< オプションを保存した
	SE_MENU_IP_TYPE, ///< IP を1文字入れた
	SE_MENU_IP_DELETE, ///< IP を1文字消した
	SE_RESULT_RANK, ///< 結果画面で順位を出した
	SE_ONLINE_CONNECTED, ///< オンラインでつながった
	SE_ONLINE_JOINED, ///< ほかの人がロビーに入ってきた
	SE_ONLINE_FAILED, ///< つながらなかった
	SE_ONLINE_LOST, ///< 通信が切れた
	SE_MATCH_GO, ///< 試合が始まった（ゴング）
	SE_MATCH_TIME_WARN, ///< 残り10秒から1秒ごと
	SE_MATCH_TIME_UP, ///< 時間切れ
	SE_MATCH_SCORE, ///< 相手を場外にした（決めた人に聞こえる）
	SE_MATCH_LOSE, ///< 自分が場外になった（その人に聞こえる）
	SE_MOVE_JUMP, ///< 地上から跳んだ
	SE_MOVE_AIR_JUMP, ///< 空中ジャンプ
	SE_MOVE_LAND, ///< 着地した
	SE_MOVE_LAND_HEAVY, ///< 高い所から着地した
	SE_MOVE_DASH, ///< ダッシュした（地上・空中）
	SE_MOVE_STEP, ///< 足音（走っている間）
	SE_MOVE_RECOVER, ///< 場外から腕で戻った（斜め上への突進・上への跳ね）
	SE_MOVE_RESPAWN, ///< 復活した
	SE_MOVE_LIFT_START, ///< Ｇで高所へ移りはじめた
	SE_MOVE_LIFT_ARRIVE, ///< Ｇで高所に着いた
	SE_MOVE_PLATFORM_PASS, ///< 高台を下から通り抜けた
	SE_HIT_LIGHT, ///< 被弾（小）
	SE_HIT_MEDIUM, ///< 被弾（中）
	SE_HIT_HEAVY, ///< 被弾（大）
	SE_HIT_FINISH, ///< 決め手の「ドンッ」（被弾（大）に重ねる）
	SE_HIT_LAUNCH, ///< 強く吹っ飛んだ（風を切る）
	SE_HIT_WALL, ///< 吹っ飛び中に壁にぶつかった
	SE_OUT_WALL, ///< 横の場外の壁を越えた
	SE_OUT_FALL, ///< 下へ落ちて場外
	SE_GRABBED, ///< 触手でつかまれた（つかまれた人に聞こえる）
	SE_ESCAPED, ///< 連打で抜け出した
	SE_STUN_ON, ///< しびれた
	SE_STUN_OFF, ///< しびれが解けた
	SE_BURN_LOOP, ///< 燃えている間（くり返す）
	SE_BURN_OFF, ///< 火が消えた
	SE_INVINCIBLE_END, ///< 復活の無敵が切れた
	SE_PERCENT_DANGER, ///< % が危ない所を越えた
	SE_LOCK_ON, ///< ロックオンした
	SE_LOCK_OFF, ///< ロックオンが外れた
	SE_LOCK_CHANGE, ///< 狙う相手が変わった
	SE_CAMERA_MODE, ///< カメラの状態を切り替えた（今は鳴らさない。No.237 で操作の切り替えをなくした）
	SE_CAPSULE_APPEAR, ///< 腕カプセルが出てきた
	SE_CAPSULE_PICK, ///< 腕カプセルを拾った
	SE_ARM_LOW, ///< 耐久が残りわずか
	SE_ARM_BARE, ///< 腕が壊れて素手になった
	SE_ARM_CHARGED, ///< 長押しのためが満ちた
	SE_TENTACLE_REACH, ///< 触手を伸ばした
	SE_TENTACLE_GRAB, ///< 触手でつかんだ
	SE_TENTACLE_THROW, ///< つかんだ相手を投げた
	SE_TENTACLE_SPIN, ///< 長押しで振り回した
	SE_TENTACLE_EMPTY, ///< 何もつかめず戻った
	SE_TENTACLE_SQUEEZE, ///< つかんだ相手を連打で締め付けた
	SE_HAMMER_HIT, ///< 単押しが当たった
	SE_HAMMER_SWING, ///< 単押しの空振り
	SE_HAMMER_WAVE_HIT, ///< 衝撃波が当たった
	SE_KNUCKLE_RUSH_HIT, ///< 突進が当たった
	SE_KNUCKLE_SWING, ///< パンチの空振り
	SE_KATANA_SWING2, ///< 単押しの2振り目
	SE_KATANA_SWING3, ///< 単押しの3振り目（いちばん大きい振り）
	SE_KATANA_ARRIVE, ///< 長押しのワープで着いた
	SE_LASER_HIT, ///< 単発が当たった
	SE_LASER_FULL, ///< 溜めが満ちた
	SE_LASER_PIERCE, ///< 砲が相手を貫いた
	SE_SPEAR_SWING, ///< 突きの空振り
	SE_FLAIL_HEAVY, ///< 強く当てたときの重い衝撃
	SE_FLAIL_REWIND, ///< 鎖を巻き戻す
	SE_MISSILE_EMPTY, ///< 撃つ相手がいない
	SE_MISSILE_FLY, ///< ミサイルが飛んでいる（くり返す）
	SE_GIMMICK_PAD, ///< ジャンプ台で跳んだ
	SE_GIMMICK_BELT, ///< ダッシュ板で加速した
	SE_GIMMICK_PILLAR_CRACK, ///< 柱にヒビが入った（倒れる前）
	SE_GIMMICK_PILLAR_FALL, ///< 柱が倒れた
	SE_GIMMICK_PILLAR_HIT, ///< 倒れた柱に当たった

	// Toybox の追加音
	SE_MENU_INVALID, ///< 操作不可
	SE_MENU_COLOR, ///< カラー変更
	SE_MENU_READY, ///< 準備完了
	SE_MENU_OPTIONS_OPEN, ///< 設定を開く
	SE_MENU_OPTIONS_CLOSE, ///< 設定を閉じる
	SE_MENU_STICKER, ///< シールの画面遷移
	SE_MENU_BOOT, ///< 箱が開く
	SE_MATCH_THREE, ///< 3
	SE_MATCH_TWO, ///< 2
	SE_MATCH_ONE, ///< 1
	SE_MATCH_CROWN, ///< 首位交代
	SE_MATCH_KO, ///< 撃破
	SE_MATCH_DOUBLE, ///< 連続撃破2
	SE_MATCH_TRIPLE, ///< 連続撃破3
	SE_MATCH_MULTI, ///< 連続撃破4以上
	SE_MATCH_FINISH, ///< 試合終了
	SE_MATCH_VS, ///< 対戦者紹介
	SE_RESULT_TALLY, ///< 得点加算
	SE_RESULT_FIRST, ///< 優勝
	SE_RESULT_MEDAL, ///< 個人表彰
	SE_RESULT_CONFETTI, ///< 紙吹雪
	SE_RESULT_POSE, ///< 勝利ポーズ
	SE_OUT_TOP, ///< 天井場外
	SE_TENTACLE_RETURN, ///< 巻き戻す
	SE_KNUCKLE_PIN, ///< 杭の飛び出し
	SE_LASER_CANCEL, ///< 溜め解除
	SE_SPEAR_LEAP, ///< 跳躍
	SE_SPEAR_DIVE, ///< 急降下開始
	SE_SPEAR_FALL, ///< 急降下中
	SE_SPEAR_SLAM, ///< 急降下着地
	SE_SPEAR_STAB3, ///< 3段目
	SE_FLAIL_STOP, ///< 回転停止
	SE_MISSILE_ARM, ///< 腕から発射
	SE_MISSILE_LOCKED, ///< ロック完了
	SE_GIMMICK_BELT_HIT, ///< 加速衝突
	SE_GIMMICK_PILLAR_WARN, ///< 柱の警告
	SE_STUN_LOOP, ///< しびれ中
	SE_SLOW_ON, ///< 減速
	SE_SLOW_OFF, ///< 減速終了
	SE_THORN, ///< 茨
	SE_HIDE_ON, ///< 隠れる
	SE_HIDE_OFF, ///< 再表示
	SE_STRONG_WARN, ///< 最強予告
	SE_STRONG_APPEAR, ///< 最強出現
	SE_STRONG_PICK, ///< 最強装着
	SE_STRONG_FIST, ///< 巨大拳出現
	SE_STRONG_HIT, ///< 巨大拳命中
	SE_STRONG_LEAP, ///< 最強跳躍
	SE_STRONG_DIVE, ///< 最強降下
	SE_STRONG_SLAM, ///< 最強叩きつけ
	SE_STRONG_WAVE, ///< 衝撃波
	SE_STRONG_RETURN, ///< 最強再出現
	SE_AMBIENT_ROOM, ///< 子ども部屋
	SE_AMBIENT_STATION, ///< 廃駅
	SE_AMBIENT_CITY, ///< ビル街
	SE_AMBIENT_MARKET, ///< 市場
	SE_AMBIENT_ARENA, ///< コロシアム
	SE_AMBIENT_POST, ///< 郵便局
	SE_AMBIENT_ISLAND, ///< 浮島
	SE_MOVE_STEP_DESK, ///< 木の机
	SE_MOVE_STEP_BLOCK, ///< 積み木
	SE_MOVE_STEP_PLASTIC, ///< プラスチック
	SE_MOVE_STEP_BOOK, ///< 本・紙
	SE_MOVE_STEP_CLOTH, ///< 布
	SE_MOVE_STEP_RUBBER, ///< ゴム
	SE_SPEAR_SWING2, ///< 2段目の突き
	SE_SPEAR_SWING3, ///< 3段目の突き
	SE_MENU_BATTLE_PREVIEW, ///< 戦闘音量の試聴
	SE_MENU_TUTORIAL, ///< 操作ガイドを開く
	SE_MENU_LOAD, ///< ロード完了
	SE_MENU_DISCONNECT, ///< パッド切断
	SE_MENU_RECONNECT, ///< パッド復帰
	SE_RESULT_SECOND, ///< 2位
	SE_RESULT_THIRD, ///< 3位
	SE_RESULT_FOURTH, ///< 4位
	SE_ARM_COMBINE, ///< 合体演出候補
	SE_MATCH_TICK3, ///< 残り3秒
	SE_MATCH_TICK2, ///< 残り2秒
	SE_MATCH_TICK1, ///< 残り1秒
	SE_MENU_JOIN1, ///< 1P参加
	SE_MENU_JOIN2, ///< 2P参加
	SE_MENU_JOIN3, ///< 3P参加
	SE_MENU_JOIN4, ///< 4P参加
	SE_TENTACLE_EQUIP, ///< 個別装着
	SE_HAMMER_EQUIP, ///< 個別装着
	SE_KNUCKLE_EQUIP, ///< 個別装着
	SE_KATANA_EQUIP, ///< 個別装着
	SE_LASER_EQUIP, ///< 個別装着
	SE_SPEAR_EQUIP, ///< 個別装着
	SE_FLAIL_EQUIP, ///< 個別装着
	SE_MISSILE_EQUIP, ///< 個別装着
	SE_COUNT ///< 効果音の数（鳴らす名前ではない）
};

/// @brief オプションで音量を分けて変えるジャンル（physics/scenecalc.h の SOUND_ITEM と同じ並び）
enum SE_VOLUME
{
	SE_VOLUME_MASTER, ///< 全体（ほかのジャンルにも掛かる）
	SE_VOLUME_MENU, ///< メニューの音（カーソル・決定・戻る）
	SE_VOLUME_BATTLE, ///< 戦闘の効果音（腕・触手）
	SE_VOLUME_COUNT ///< ジャンルの数（変える名前ではない）
};

/// @brief 効果音のファイルを全部読み込む（SoundInitialize のあとに1回呼ぶ。読めなかった音は鳴らないだけ）
void SeInitialize(void);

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

/// @brief 効果音を1回鳴らす（場所を使わず、真ん中で鳴らす。メニューの音など）
/// @param id 鳴らす音
/// @param volume 表の音量に掛ける倍率（1.0 で表のまま）
/// @return 鳴らした音の番号（SoundStop で止められる。鳴らせなかったら -1）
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
	int m_Voice = -1; // SoundPlay の番号（鳴らしていなければ -1）
	bool m_Spatial = false; // 場所つきで鳴らしたか
	float m_Volume = 1.0f; // 表の音量と倍率を掛けた大きさ（場所で決まる倍率を掛ける前）
	int m_SlotA = -1; // 音に関わる人
};

/// @brief タイトルの曲を開始・継続する（true：タイトル、false：退出して停止）
void SeUpdateTitle(bool title);
/// @brief 環境音を繰り返し、停止用の番号を返す
int SeStartAmbient(SE_ID id);
#ifdef _DEBUG
/// @brief 試聴候補を移動して再生する（0 は選択中を再生）
void SePreview(int offset);
/// @brief 試聴中のファイル名と番号
const char* SePreviewLabel();
/// @brief 試聴を止める
void SeStopPreview();
#endif

#include "audio/se.h"

#include <random>
#include "audio/sound.h"

namespace
{
	/// 1つの効果音の候補のファイルと音量
	struct SE_ENTRY
	{
		SE_ID Id;
		float Volume;
		const char* Files[4]; // 候補（複数あれば鳴らすたびにランダム。空きは nullptr）
		float Pitch = 1.0f; // 再生の速さ（1.0 で元のまま。小さくすると低く・ゆっくり＝重く聞こえる）
		float TailSeconds = 0.0f; // 0 より大きければ、この長さで余韻を切る（ファイルは変えない）
	};
	static constexpr float TAIL_FADE_SECONDS = 0.25f; // 余韻を切るときに、だんだん小さくする長さ

	// 調整用の値
	// オプションの音量：0〜VOLUME_STEPS の段で、1段は 100% ÷ VOLUME_STEPS。はじめは 100%。
	static constexpr int VOLUME_STEPS = 10;
	static constexpr int VOLUME_DEFAULT_LEVEL = VOLUME_STEPS;
	// フォルダ名は長いので、まとめておく。
#define SE_DIR "assets/sounds/se/"
#define SE_MENU SE_DIR "選択画面/選択・カーソル移動/"
#define SE_ARM SE_DIR "戦闘中/腕/"
#define SE_K SE_DIR "仮_Kenney/"
	// 「(1)」「(2)」のないものが2つある音（刀のヒット・刀の移動・レーザーの溜め・ミサイルのロックオン・爆発）は、
	// サウンド担当と話し合って決めるまで、1つ目（仮）を使う。入れ替えるときはここのファイル名を変える。
	// 触手を戻したときの音は、サウンド担当の README で「いらない」となっているので鳴らさない。
	// No.195 の試聴：呼び出しで音を入れ替えたもの（触手の伸ばす＝振り回したとき、振り回し＝振り回したときのヒット音、
	// ナックルの空振り＝刀空振り、槍の単押しの命中＝刀単押しヒット2）は、各腕の .cpp で選んでいる。
	// メカガールの声（キャラ選択の案内・決定・攻撃・被弾・落下）は No.207 で消した。
	// 使わなくなった音（ミサイルのロックオン、触手の伸ばしたとき）も、
	// ほかで使うかもしれないので表には残す。
	const SE_ENTRY SE_TABLE[] = {
		{ SE_MENU_CURSOR, 0.6f, { SE_MENU "カーソル移動7.wav" } },
		{ SE_MENU_DECIDE, 0.8f, { SE_MENU "決定.wav" } },
		{ SE_MENU_BACK, 0.8f, { SE_MENU "戻る.wav" } },

		{ SE_ARM_BREAK, 1.0f, { SE_ARM "00_共通/腕の破壊音.wav" } },
		{ SE_ARM_HOLD, 0.6f, { SE_ARM "00_共通/長押し中(ループじゃない).wav" } },
		{ SE_ARM_GUARD, 0.9f, { SE_ARM "00_共通/防御.wav" }, 1.0f, 0.6f }, // 余韻を少し短く

		{ SE_TENTACLE_EXTEND, 0.7f, { SE_ARM "01_触手/伸ばしたとき.wav" } },
		{ SE_TENTACLE_SWING, 0.8f, { SE_ARM "01_触手/振り回したとき.wav" } },
		{ SE_TENTACLE_SWING_HIT, 0.9f, { SE_ARM "01_触手/振り回したときのヒット音.wav" } },
		{ SE_TENTACLE_SLAM, 1.0f, { SE_ARM "01_触手/敵を叩きつけたとき.wav" } },

		{ SE_HAMMER_TAP, 0.75f, { SE_ARM "02_ハンマー/ハンマー単押し.wav" } },
		{ SE_HAMMER_HOLD, 1.25f, { SE_ARM "02_ハンマー/ハンマー長押し.wav" } },

		{ SE_KNUCKLE_TAP, 0.7f, { SE_ARM "03_ナックル/ナックル単押し (1).wav", SE_ARM "03_ナックル/ナックル単押し (2).wav", SE_ARM "03_ナックル/ナックル単押し (3).wav" } },
		{ SE_KNUCKLE_MISS, 0.7f, { SE_ARM "03_ナックル/ナックル空振り.wav" } },
		{ SE_KNUCKLE_HOLD, 1.25f, { SE_ARM "03_ナックル/ナックル長押し.wav" } },

		{ SE_KATANA_HIT, 0.9f, { SE_ARM "04_刀/刀単押しヒット.wav" } }, // 単押しで当てたときは arm_katana.cpp で少し下げる
		{ SE_KATANA_HIT2, 0.9f, { SE_ARM "04_刀/刀単押しヒット2.wav" } },
		{ SE_KATANA_MISS, 0.7f, { SE_ARM "04_刀/刀空振り.wav" } },
		{ SE_KATANA_DASH, 0.9f, { SE_ARM "04_刀/刀長押し移動1.wav" } }, // 刀長押し移動2.wav は使わない（No.195）

		{ SE_LASER_SHOT, 0.8f, { SE_ARM "05_レーザー/レーザー単押し.wav" } },
		{ SE_LASER_CHARGE, 0.7f, { SE_ARM "05_レーザー/レーザー長押し溜め.wav" } }, // 溜め2は冒頭が発射に似るので保留
		{ SE_LASER_CANNON, 1.5f, { SE_ARM "05_レーザー/レーザー長押し発射.wav" } },

		{ SE_SPEAR_THROW, 0.8f, { SE_ARM "06_槍/槍投げ.wav" } },
		{ SE_SPEAR_STAB, 1.0f, { SE_ARM "06_槍/槍が刺さったとき.wav" } },
		{ SE_SPEAR_PULL, 0.8f, { SE_ARM "06_槍/槍ヒット時移動.wav" } },

		{ SE_FLAIL_SPIN, 0.7f, { SE_ARM "07_モーニングスター/モーニングスター振り回しているとき.wav" }, 0.85f }, // 低く・ゆっくりで重く
		{ SE_FLAIL_HIT, 1.0f, { SE_ARM "07_モーニングスター/モーニングスター攻撃時.wav" } },
		{ SE_FLAIL_CHAIN, 0.65f, { SE_ARM "07_モーニングスター/モーニングスター鎖.wav" }, 1.0f, 0.9f }, // 少し下げて余韻を短く

		{ SE_MISSILE_LOCK, 0.7f, { SE_ARM "08_ミサイル/ロックオン2.wav" } }, // No.195 でロックオンは鳴らさないことにした
		{ SE_MISSILE_FIRE, 0.8f, { SE_ARM "08_ミサイル/発射.wav" } },
		{ SE_MISSILE_EXPLODE, 1.0f, { SE_ARM "08_ミサイル/爆発1.wav" } }, // 候補：爆発2.wav（評価は良い。今は1だけ）

		// 仮の効果音（Kenney の CC0 素材。どの音も最大 -3 dBFS にそろえてあるので、ここの音量で合わせる）
		{ SE_MENU_GAME_START, 0.80f, { SE_K "214_メニューの音/GAMESTARTを押した_候補1.wav" } },
		{ SE_MENU_JOIN, 0.70f, { SE_K "214_メニューの音/参加した_候補1.wav" } },
		{ SE_MENU_ALL_READY, 0.80f, { SE_K "214_メニューの音/全員が準備OK_候補1.wav", SE_K "214_メニューの音/全員が準備OK_候補4.wav" } },
		{ SE_MENU_MAP_DECIDED, 0.80f, { SE_K "214_メニューの音/マップを決めて試合へ_候補1.wav", SE_K "214_メニューの音/マップを決めて試合へ_候補2.wav" } },
		{ SE_MENU_CHARACTER, 0.60f, { SE_K "221_細かい仕上げの音/メニュー_キャラを切り替えた_候補1.wav", SE_K "221_細かい仕上げの音/メニュー_キャラを切り替えた_候補2.wav", SE_K "221_細かい仕上げの音/メニュー_キャラを切り替えた_候補3.wav" } },
		{ SE_MENU_MAP, 0.60f, { SE_K "221_細かい仕上げの音/メニュー_マップを切り替えた_候補2.wav", SE_K "221_細かい仕上げの音/メニュー_マップを切り替えた_候補3.wav" } },
		{ SE_MENU_PAUSE_OPEN, 0.70f, { SE_K "221_細かい仕上げの音/メニュー_ポーズを開いた_候補1.wav" } },
		{ SE_MENU_PAUSE_CLOSE, 0.70f, { SE_K "221_細かい仕上げの音/メニュー_ポーズを閉じた_候補1.wav" } },
		{ SE_MENU_EDGE, 0.60f, { SE_K "221_細かい仕上げの音/メニュー_値が端まで来た_候補1.wav" } },
		{ SE_MENU_SAVED, 0.70f, { SE_K "221_細かい仕上げの音/メニュー_保存した_候補1.wav" } },
		{ SE_MENU_IP_TYPE, 0.50f, { SE_K "221_細かい仕上げの音/メニュー_IPを1文字入れた_候補1.wav", SE_K "221_細かい仕上げの音/メニュー_IPを1文字入れた_候補2.wav" } },
		{ SE_MENU_IP_DELETE, 0.50f, { SE_K "221_細かい仕上げの音/メニュー_IPを1文字消した_候補1.wav" } },
		{ SE_RESULT_RANK, 0.80f, { SE_K "220_結果画面・ロックオン・オンライン/結果_順位の表示_候補1.wav" } },
		{ SE_ONLINE_CONNECTED, 0.80f, { SE_K "220_結果画面・ロックオン・オンライン/オンライン_つながった_候補1.wav" } },
		{ SE_ONLINE_JOINED, 0.70f, { SE_K "220_結果画面・ロックオン・オンライン/オンライン_入ってきた_候補1.wav" } },
		{ SE_ONLINE_FAILED, 0.80f, { SE_K "220_結果画面・ロックオン・オンライン/オンライン_つながらない_候補1.wav", SE_K "220_結果画面・ロックオン・オンライン/オンライン_つながらない_候補2.wav" } },
		{ SE_ONLINE_LOST, 0.80f, { SE_K "220_結果画面・ロックオン・オンライン/オンライン_切れた_候補1.wav" } },
		{ SE_MATCH_GO, 0.90f, { SE_K "208_試合の始まりと終わり・得点/試合開始_GO_候補3.wav" } },
		{ SE_MATCH_GO_BEEP, 0.60f, { SE_K "208_試合の始まりと終わり・得点/試合開始_GO（声なし）_候補1.wav" } },
		{ SE_MATCH_TIME_WARN, 0.60f, { SE_K "208_試合の始まりと終わり・得点/残り時間の警告_候補3.wav" } },
		{ SE_MATCH_TIME_UP, 0.90f, { SE_K "208_試合の始まりと終わり・得点/時間切れ_TIMEUP_候補2.wav", SE_K "208_試合の始まりと終わり・得点/時間切れ_TIMEUP_候補5.wav" } },
		{ SE_MATCH_SCORE, 0.80f, { SE_K "208_試合の始まりと終わり・得点/得点_相手を場外にした_候補1.wav", SE_K "208_試合の始まりと終わり・得点/得点_相手を場外にした_候補2.wav" } },
		{ SE_MATCH_LOSE, 0.80f, { SE_K "208_試合の始まりと終わり・得点/失点_自分が場外になった_候補1.wav" } },
		{ SE_MOVE_JUMP, 0.50f, { SE_K "209_キャラの基本の動き/ジャンプ_候補2.wav", SE_K "209_キャラの基本の動き/ジャンプ_候補4.wav" } },
		{ SE_MOVE_AIR_JUMP, 0.50f, { SE_K "215_キャラの動き・つかまれる/空中ジャンプ_候補1.wav", SE_K "215_キャラの動き・つかまれる/空中ジャンプ_候補2.wav", SE_K "215_キャラの動き・つかまれる/空中ジャンプ_候補3.wav", SE_K "215_キャラの動き・つかまれる/空中ジャンプ_候補4.wav" } },
		{ SE_MOVE_LAND, 0.50f, { SE_K "209_キャラの基本の動き/着地_軽い_候補1.wav", SE_K "209_キャラの基本の動き/着地_軽い_候補2.wav" } },
		{ SE_MOVE_LAND_HEAVY, 0.70f, { SE_K "209_キャラの基本の動き/着地_重い_候補1.wav", SE_K "209_キャラの基本の動き/着地_重い_候補2.wav", SE_K "209_キャラの基本の動き/着地_重い_候補4.wav" } },
		{ SE_MOVE_DASH, 0.60f, { SE_K "209_キャラの基本の動き/ダッシュ_候補3.wav", SE_K "209_キャラの基本の動き/ダッシュ_候補4.wav" } },
		{ SE_MOVE_STEP, 0.30f, { SE_K "215_キャラの動き・つかまれる/足音_ふつう_候補1.wav", SE_K "215_キャラの動き・つかまれる/足音_ふつう_候補2.wav", SE_K "215_キャラの動き・つかまれる/足音_ふつう_候補3.wav", SE_K "215_キャラの動き・つかまれる/足音_ふつう_候補4.wav" } },
		{ SE_MOVE_RECOVER, 0.70f, { SE_K "209_キャラの基本の動き/場外から腕で戻る_候補2.wav" } },
		{ SE_MOVE_RESPAWN, 0.80f, { SE_K "209_キャラの基本の動き/復活_候補3.wav" } },
		{ SE_MOVE_LIFT_START, 0.70f, { SE_K "215_キャラの動き・つかまれる/G_始まり_候補2.wav", SE_K "215_キャラの動き・つかまれる/G_始まり_候補3.wav" } },
		{ SE_MOVE_LIFT_ARRIVE, 0.70f, { SE_K "215_キャラの動き・つかまれる/G_高所に着いた_候補1.wav" } },
		{ SE_MOVE_PLATFORM_PASS, 0.40f, { SE_K "221_細かい仕上げの音/高台を通り抜けた_候補1.wav" } },
		{ SE_HIT_LIGHT, 0.60f, { SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/被弾_小_候補1.wav", SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/被弾_小_候補2.wav" } },
		{ SE_HIT_MEDIUM, 0.70f, { SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/被弾_中_候補1.wav", SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/被弾_中_候補2.wav", SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/被弾_中_候補3.wav", SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/被弾_中_候補4.wav" } },
		{ SE_HIT_HEAVY, 0.85f, { SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/被弾_大_候補2.wav", SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/被弾_大_候補3.wav", SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/被弾_大_候補4.wav" } },
		{ SE_HIT_FINISH, 0.90f, { SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/決め手_ドンッ_候補2.wav", SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/決め手_ドンッ_候補3.wav" } },
		{ SE_HIT_LAUNCH, 0.60f, { SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/強く吹っ飛んだ_風を切る_候補1.wav", SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/強く吹っ飛んだ_風を切る_候補2.wav" } },
		{ SE_HIT_WALL, 0.80f, { SE_K "215_キャラの動き・つかまれる/吹っ飛び中に壁にぶつかった_候補1.wav", SE_K "215_キャラの動き・つかまれる/吹っ飛び中に壁にぶつかった_候補3.wav" } },
		{ SE_OUT_WALL, 0.90f, { SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/DEADLINEを越えた_候補2.wav" } },
		{ SE_OUT_FALL, 0.90f, { SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/下へ落ちて場外_候補1.wav", SE_K "210_攻撃を受ける・吹っ飛ぶ・場外/下へ落ちて場外_候補2.wav" } },
		{ SE_GRABBED, 0.70f, { SE_K "215_キャラの動き・つかまれる/触手でつかまれた_候補1.wav" } },
		{ SE_ESCAPED, 0.80f, { SE_K "215_キャラの動き・つかまれる/連打で抜け出した_候補1.wav" } },
		{ SE_STUN_ON, 0.70f, { SE_K "218_状態異常/しびれ_かかった_候補3.wav" } },
		{ SE_STUN_OFF, 0.60f, { SE_K "218_状態異常/しびれ_解けた_候補1.wav" } },
		{ SE_BURN_LOOP, 0.40f, { SE_K "218_状態異常/燃える_燃えている間（ループ）_候補1.wav", SE_K "218_状態異常/燃える_燃えている間（ループ）_候補2.wav" } },
		{ SE_BURN_OFF, 0.60f, { SE_K "218_状態異常/燃える_消えた_候補3.wav" } },
		{ SE_INVINCIBLE_END, 0.50f, { SE_K "221_細かい仕上げの音/無敵が切れた_候補2.wav" } },
		{ SE_PERCENT_DANGER, 0.60f, { SE_K "221_細かい仕上げの音/パーセントが危ない_候補1.wav" } },
		{ SE_LOCK_ON, 0.60f, { SE_K "220_結果画面・ロックオン・オンライン/ロックオンした_候補1.wav", SE_K "220_結果画面・ロックオン・オンライン/ロックオンした_候補3.wav" } },
		{ SE_LOCK_OFF, 0.50f, { SE_K "220_結果画面・ロックオン・オンライン/ロックオンが外れた_候補1.wav", SE_K "220_結果画面・ロックオン・オンライン/ロックオンが外れた_候補2.wav" } },
		{ SE_LOCK_CHANGE, 0.50f, { SE_K "221_細かい仕上げの音/狙う相手が変わった_候補1.wav" } },
		{ SE_CAMERA_MODE, 0.50f, { SE_K "221_細かい仕上げの音/カメラを切り替えた_候補1.wav", SE_K "221_細かい仕上げの音/カメラを切り替えた_候補2.wav" } },
		{ SE_CAPSULE_APPEAR, 0.60f, { SE_K "216_腕の共通/腕カプセルが出てきた_候補1.wav", SE_K "216_腕の共通/腕カプセルが出てきた_候補2.wav" } },
		{ SE_CAPSULE_PICK, 0.80f, { SE_K "212_腕カプセルとパリィ/腕カプセルを拾った_候補2.wav", SE_K "212_腕カプセルとパリィ/腕カプセルを拾った_候補4.wav" } },
		{ SE_ARM_LOW, 0.60f, { SE_K "216_腕の共通/耐久が残りわずか_候補1.wav" } },
		{ SE_ARM_BARE, 0.70f, { SE_K "221_細かい仕上げの音/素手になった_候補1.wav", SE_K "221_細かい仕上げの音/素手になった_候補2.wav" } },
		{ SE_ARM_GUARD_UP, 0.60f, { SE_K "216_腕の共通/ガードを構えた_候補1.wav", SE_K "216_腕の共通/ガードを構えた_候補2.wav" } },
		{ SE_ARM_CHARGED, 0.60f, { SE_K "216_腕の共通/ためが満ちた_候補2.wav", SE_K "216_腕の共通/ためが満ちた_候補3.wav" } },
		{ SE_TENTACLE_REACH, 0.60f, { SE_K "217_腕ごとの残り/触手_伸ばす_候補1.wav", SE_K "217_腕ごとの残り/触手_伸ばす_候補2.wav" } },
		{ SE_TENTACLE_GRAB, 0.80f, { SE_K "211_腕の当たりの音/触手_つかんだ_候補1.wav", SE_K "211_腕の当たりの音/触手_つかんだ_候補3.wav" } },
		{ SE_TENTACLE_THROW, 0.80f, { SE_K "211_腕の当たりの音/触手_投げた_候補2.wav" } },
		{ SE_TENTACLE_SPIN, 0.70f, { SE_K "217_腕ごとの残り/触手_振り回す_候補3.wav" } },
		{ SE_TENTACLE_EMPTY, 0.50f, { SE_K "217_腕ごとの残り/触手_何もつかめず戻った_候補1.wav", SE_K "217_腕ごとの残り/触手_何もつかめず戻った_候補3.wav" } },
		{ SE_HAMMER_HIT, 0.85f, { SE_K "211_腕の当たりの音/ハンマー_単押しが当たった_候補3.wav" } },
		{ SE_HAMMER_SWING, 0.60f, { SE_K "217_腕ごとの残り/ハンマー_空振り_候補1.wav" } },
		{ SE_HAMMER_WAVE_HIT, 0.85f, { SE_K "217_腕ごとの残り/ハンマー_衝撃波が当たった_候補1.wav", SE_K "217_腕ごとの残り/ハンマー_衝撃波が当たった_候補3.wav" } },
		{ SE_KNUCKLE_RUSH_HIT, 0.90f, { SE_K "211_腕の当たりの音/ナックル_突進が当たった_候補1.wav", SE_K "211_腕の当たりの音/ナックル_突進が当たった_候補3.wav" } },
		{ SE_KNUCKLE_SWING, 0.60f, { SE_K "217_腕ごとの残り/ナックル_空振り_候補2.wav" } },
		{ SE_KATANA_SWING2, 0.70f, { SE_K "217_腕ごとの残り/刀_2振り目_候補1.wav" } },
		{ SE_KATANA_SWING3, 0.80f, { SE_K "217_腕ごとの残り/刀_3振り目_候補1.wav", SE_K "217_腕ごとの残り/刀_3振り目_候補3.wav" } },
		{ SE_KATANA_ARRIVE, 0.80f, { SE_K "217_腕ごとの残り/刀_ワープで着いた_候補1.wav" } },
		{ SE_LASER_HIT, 0.70f, { SE_K "211_腕の当たりの音/レーザー_単発が当たった_候補1.wav", SE_K "211_腕の当たりの音/レーザー_単発が当たった_候補2.wav" } },
		{ SE_LASER_FULL, 0.70f, { SE_K "211_腕の当たりの音/レーザー_溜めが満ちた_候補2.wav", SE_K "211_腕の当たりの音/レーザー_溜めが満ちた_候補3.wav" } },
		{ SE_LASER_PIERCE, 0.90f, { SE_K "211_腕の当たりの音/レーザー_砲が貫いた_候補2.wav" } },
		{ SE_SPEAR_SWING, 0.60f, { SE_K "217_腕ごとの残り/槍_突きの空振り_候補2.wav" } },
		{ SE_FLAIL_HEAVY, 0.90f, { SE_K "211_腕の当たりの音/モーニングスター_重い衝撃_候補3.wav", SE_K "211_腕の当たりの音/モーニングスター_重い衝撃_候補4.wav" } },
		{ SE_FLAIL_REWIND, 0.60f, { SE_K "217_腕ごとの残り/モーニングスター_鎖を巻き戻す_候補1.wav", SE_K "217_腕ごとの残り/モーニングスター_鎖を巻き戻す_候補2.wav", SE_K "217_腕ごとの残り/モーニングスター_鎖を巻き戻す_候補3.wav" } },
		{ SE_MISSILE_EMPTY, 0.60f, { SE_K "221_細かい仕上げの音/ミサイル_撃つ相手がいない_候補1.wav", SE_K "221_細かい仕上げの音/ミサイル_撃つ相手がいない_候補2.wav" } },
		{ SE_MISSILE_FLY, 0.25f, { SE_K "221_細かい仕上げの音/ミサイル_飛んでいる音（ループ）_候補3.wav" } },
		{ SE_GIMMICK_PAD, 0.80f, { SE_K "213_マップのギミック/ジャンプ台_候補1.wav", SE_K "213_マップのギミック/ジャンプ台_候補3.wav" } },
		{ SE_GIMMICK_BELT, 0.70f, { SE_K "219_マップのギミックの残り/ダッシュ板で加速した_候補1.wav" } },
		{ SE_GIMMICK_PILLAR_CRACK, 0.80f, { SE_K "219_マップのギミックの残り/柱にヒビ_候補3.wav" } },
		{ SE_GIMMICK_PILLAR_FALL, 1.00f, { SE_K "213_マップのギミック/柱が倒れた_候補1.wav", SE_K "213_マップのギミック/柱が倒れた_候補4.wav" } },
		{ SE_GIMMICK_PILLAR_HIT, 0.85f, { SE_K "219_マップのギミックの残り/倒れた柱に当たった_候補1.wav" } },
	};
#undef SE_DIR
#undef SE_MENU
#undef SE_ARM
#undef SE_K

	static_assert(sizeof(SE_TABLE) / sizeof(SE_TABLE[0]) == SE_COUNT, "SE_TABLE に全部の SE_ID を1行ずつ書く");

	/// 読み込んだ効果音（候補ごとの音の番号と、表の音量）
	struct SE_LOADED
	{
		int Sounds[4] = { -1, -1, -1, -1 };
		int Count = 0;
		float Volume = 1.0f;
		float Pitch = 1.0f;
	};

	SE_LOADED s_Loaded[SE_COUNT];
	// 候補を選ぶ乱数。ゲームの乱数（オンラインで全員そろえる）とは別にする。
	std::minstd_rand s_Random(12345u);
	SE_LISTENER s_Listeners[SE_LISTENER_MAX];
	int s_ListenerCount = 0;
	// オプションの音量の段（ジャンルごと。SeInitialize では戻さない）
	int s_VolumeLevels[SE_VOLUME_COUNT] = { VOLUME_DEFAULT_LEVEL, VOLUME_DEFAULT_LEVEL, VOLUME_DEFAULT_LEVEL };

	// 効果音がどのジャンルの音量で鳴るか。
	SE_VOLUME GetGenre(SE_ID id)
	{
		switch (id) {
		case SE_MENU_CURSOR:
		case SE_MENU_DECIDE:
		case SE_MENU_BACK:
		case SE_MENU_GAME_START:
		case SE_MENU_JOIN:
		case SE_MENU_ALL_READY:
		case SE_MENU_MAP_DECIDED:
		case SE_MENU_CHARACTER:
		case SE_MENU_MAP:
		case SE_MENU_PAUSE_OPEN:
		case SE_MENU_PAUSE_CLOSE:
		case SE_MENU_EDGE:
		case SE_MENU_SAVED:
		case SE_MENU_IP_TYPE:
		case SE_MENU_IP_DELETE:
		case SE_RESULT_RANK:
		case SE_ONLINE_CONNECTED:
		case SE_ONLINE_JOINED:
		case SE_ONLINE_FAILED:
		case SE_ONLINE_LOST:
			return SE_VOLUME_MENU;
		default:
			return SE_VOLUME_BATTLE;
		}
	}

	// ジャンルの音量の倍率（全体は XAudio2 の出口で掛けるので、ここでは掛けない）。
	float GetGenreScale(SE_ID id)
	{
		return static_cast<float>(s_VolumeLevels[GetGenre(id)]) / VOLUME_STEPS;
	}

	// 候補を1つ選んで、決めた大きさ・左右で鳴らす。
	int PlayLoaded(SE_ID id, float volume, bool panned, float pan)
	{
		if (id < 0 || id >= SE_COUNT) return -1;
		const SE_LOADED& loaded = s_Loaded[id];
		if (loaded.Count == 0) return -1;
		const float scale = GetGenreScale(id);
		if (scale <= 0.0f) return -1; // 音量 0 のジャンルは鳴らさない
		const int pick = loaded.Count == 1 ? 0 : static_cast<int>(s_Random() % static_cast<unsigned>(loaded.Count));
		return SoundPlay(loaded.Sounds[pick], volume * scale, loaded.Pitch, panned, pan);
	}
}

void SeInitialize(void)
{
	for (const SE_ENTRY& entry : SE_TABLE) {
		SE_LOADED& loaded = s_Loaded[entry.Id];
		loaded = {};
		loaded.Volume = entry.Volume;
		loaded.Pitch = entry.Pitch;
		for (const char* file : entry.Files) {
			if (file == nullptr) continue;
			const int sound = SoundLoad(file);
			if (sound < 0) continue;
			if (entry.TailSeconds > 0.0f) SoundShortenTail(sound, entry.TailSeconds, TAIL_FADE_SECONDS);
			loaded.Sounds[loaded.Count++] = sound;
		}
	}
}

int SeGetVolumeLevel(SE_VOLUME volume)
{
	if (volume < 0 || volume >= SE_VOLUME_COUNT) return 0;
	return s_VolumeLevels[volume];
}

int SeGetVolumeLevelCount(void)
{
	return VOLUME_STEPS + 1;
}

int SeGetVolumeDefaultLevel(void)
{
	return VOLUME_DEFAULT_LEVEL;
}

void SeSetVolumeLevel(SE_VOLUME volume, int level)
{
	if (volume < 0 || volume >= SE_VOLUME_COUNT) return;
	if (level < 0) level = 0;
	if (level > VOLUME_STEPS) level = VOLUME_STEPS;
	s_VolumeLevels[volume] = level;
	// 全体は出口の音量なので、鳴っている音にもすぐ効く。
	if (volume == SE_VOLUME_MASTER) SoundSetMasterVolume(static_cast<float>(level) / VOLUME_STEPS);
}

int SeGetVolumePercent(SE_VOLUME volume)
{
	return SeGetVolumeLevel(volume) * 100 / VOLUME_STEPS;
}

int SePlay(SE_ID id, float volume)
{
	if (id < 0 || id >= SE_COUNT) return -1;
	return PlayLoaded(id, s_Loaded[id].Volume * volume, false, 0.0f);
}

void SeSetListeners(const SE_LISTENER* listeners, int count)
{
	s_ListenerCount = 0;
	for (int i = 0; listeners != nullptr && i < count && i < SE_LISTENER_MAX; ++i) s_Listeners[s_ListenerCount++] = listeners[i];
}

bool SeIsListener(int slot)
{
	for (int i = 0; i < s_ListenerCount; ++i) {
		if (s_Listeners[i].Slot == slot) return true;
	}
	return false;
}

int SePlayAt(SE_ID id, const VEC3& position, int slotA, int slotB, float volume)
{
	if (id < 0 || id >= SE_COUNT) return -1;
	// 聞き手がいない（試合の外）ときは、場所を使わずに鳴らす。
	if (s_ListenerCount == 0) return SePlay(id, volume);
	const SE_MIX mix = SeSpatialCalcMix(s_Listeners, s_ListenerCount, position, slotA, slotB);
	return PlayLoaded(id, s_Loaded[id].Volume * volume * mix.Volume, true, mix.Pan);
}

void SeVoice::Play(SE_ID id, float volume)
{
	Stop();
	m_Spatial = false;
	m_Voice = SePlay(id, volume);
}

void SeVoice::Keep(SE_ID id, float volume)
{
	if (IsPlaying()) return;
	m_Spatial = false;
	m_Voice = SePlay(id, volume);
}

void SeVoice::PlayAt(SE_ID id, const VEC3& position, int slotA, float volume)
{
	Stop();
	if (id < 0 || id >= SE_COUNT) return;
	m_Spatial = true;
	m_Volume = s_Loaded[id].Volume * volume * GetGenreScale(id);
	m_SlotA = slotA;
	m_Voice = SePlayAt(id, position, slotA, -1, volume);
}

void SeVoice::KeepAt(SE_ID id, const VEC3& position, int slotA, float volume)
{
	if (IsPlaying()) MoveTo(position);
	else PlayAt(id, position, slotA, volume);
}

void SeVoice::MoveTo(const VEC3& position)
{
	if (!m_Spatial || s_ListenerCount == 0 || !IsPlaying()) return;
	const SE_MIX mix = SeSpatialCalcMix(s_Listeners, s_ListenerCount, position, m_SlotA, -1);
	SoundSetMix(m_Voice, m_Volume * mix.Volume, mix.Pan);
}

void SeVoice::Stop(void)
{
	SoundStop(m_Voice);
	m_Voice = -1;
}

bool SeVoice::IsPlaying(void) const
{
	return SoundIsPlaying(m_Voice);
}

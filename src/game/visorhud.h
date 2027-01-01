#pragma once

#include "core/dx11.h"
#include "game/arm.h"
#include "input/inputdevicecalc.h"
#include "physics/armtutorialcalc.h"
#include "render/glyphcalc.h"

class FighterManager;
class Match;
class SceneCalc;

/// @file visorhud.h
/// @brief 今の HUD（game/hud）の上に重ねる、バイザー越しの視界のレイヤー
/// @details 奥のレイヤー（DrawBack）はバイザーの枠、手前のレイヤー（DrawFront）は左右の腕パネルと、腕を拾った・壊れた瞬間の演出、
///          拾った腕の使い方の短い映像（腕のチュートリアル映像。仕様は docs/plan/13_腕のチュートリアル映像.md）。
///          描画だけで、試合の計算や通信には関わらない。置き場所・大きさ・色は visorhud.cpp の「調整用の値」

/// @brief 自分の画面に重ねる、バイザーの枠と腕パネルのレイヤー
class VisorHud
{
public:
	/// @brief 自分の腕・体・試合への参照を受け取り、腕のアイコンと名前の画像を用意する（DX11 の初期化後）
	/// @param fighters 全員の体
	/// @param slot 自分のスロット番号
	/// @param arms 自分の腕
	/// @param match 試合
	/// @param scene 今のシーン
	void Initialize(const FighterManager& fighters, int slot, const ArmManager& arms, const Match& match, const SceneCalc& scene);

	/// @brief 演出を止め、今の装備から表示を始める（参照はそのまま）
	void Reset(void);

	/// @brief 装備の変わり目・腕が壊れた瞬間・% の増え方を読んで、演出を進める
	void Update(void);

	/// @brief 腕のチュートリアル映像の試合の記録（流した回数・押した記録）と再生を消し、ボタンの絵の機器を数え直す（試合の始め・やり直しで呼ぶ）
	void ResetTutorial(void);

	/// @brief 終盤（最強カプセルが出始める残り秒数から）に、同じ腕の映像を1試合で流す回数の上限を設定する
	/// @param limit 上限（0〜ArmTutorialRule::LATE_LIMIT_MAX。範囲の外は丸める）
	void SetTutorialLateLimit(int limit);

	/// @brief 自分の画面の大きさを設定する（1280×720 を縦横同じ倍率で縮めて当てはめる。Hud と同じ）
	/// @param width 幅（ピクセル）
	/// @param height 高さ（ピクセル）
	void SetViewSize(float width, float height);

	/// @brief 奥のレイヤー（バイザーの枠・時計と % の台）を描く（自分のビューポートで、Hud::Draw の前に呼ぶ）
	void DrawBack(void) const;

	/// @brief 手前のレイヤー（腕パネル・拾った／壊れた瞬間の演出）を描く（自分のビューポートで、Hud::Draw の後に呼ぶ）
	/// @param centerBusy 画面の真ん中に、もっと大事な表示（自分の撃破の「たおした！+1」）が出ているか（true なら拾った腕の大きなアイコンを薄くする）
	void DrawFront(bool centerBusy) const;
	/// @brief 練習中に拾った腕の写真カードに単押し・長押しの技と映像を描く
	/// @param type 拾った腕の種類
	/// @param elapsed 取得からの経過秒数（ポーズ中を除く）
	/// @param keyboard ボタンの表示を設定する（true：キーボードとマウス、false：パッド）
	void DrawPracticeClip(ARM_TYPE type, float elapsed, bool keyboard) const;

	/// @brief 「光と揺れをおさえる」を設定する（true：枠の揺れと耐久わずかの点滅を止める、false：ふつうに出す）
	/// @param calm おさえるか
	void SetCalm(bool calm) { m_Calm = calm; }

	/// @brief 上の真ん中の時計の台の四角を取得する（Hud が、頭の上の表示を重ねないために使う）
	/// @param width 1280×720 の座標での画面の幅
	/// @return 時計の台を囲む四角（1280×720 の座標）
	static RECT2D GetClockRect(float width);

private:
	bool IsVisible(void) const; // 試合中と、試合中のメニューを開いている間だけ描く
	void DrawArmPanel(int hand) const; // 左下・右下の腕パネル（腕ごとの色・アイコン・耐久の輪・名前・L / R）
	void DrawRecovery(int hand) const; // 大きな技の後隙の間、アイコンの所に、削れていく円のゲージと「硬直！」・残りの秒を出す
	void DrawEquipPop(int hand, float dim) const; // 腕を拾った瞬間、真ん中に大きく出したアイコンをパネルへ飛ばす（dim は濃さの倍率）
	void DrawLowWarning(int hand) const; // 耐久がわずかになった瞬間、画面の真ん中の下に「左の腕がこわれそう」を少しの間出す
	void DrawArmBreak(int hand) const; // 腕が壊れた瞬間、パネルのアイコンを赤く震わせ、破片を飛ばす
	XMFLOAT2 GetArmIconCenter(int hand) const; // 腕パネルのアイコンの中心（1280×720 の座標）
	void LoadTutorialClips(void); // 腕のチュートリアル映像のシートと区切りを読む（ない・読めない腕は流さない）
	void UpdateTutorial(float dt); // 腕の変わり目で映像を始め、壊れた・場外・時間切れで止めて消す。押した記録も取る
	int GetActiveDevice(void) const; // このフレームに入力のあった機器（なければ -1）
	void DrawTutorial(int hand) const; // 名前の板の先に、映像と単押し・長押しのボタンの絵を出す
	void DrawTutorialButton(int hand, float x, float y, bool pressed, float bright, float alpha) const; // ボタンの絵（パッドは L1 / R1、キーボードはマウス。bright は今の区間なら 1）

	/// @brief 腕の名前を替えるときの、立方体を回すような切り替え
	struct ARM_FLIP
	{
		ARM_TYPE Previous = ARM_TYPE_NONE;	///< 前の腕
		ARM_TYPE Current = ARM_TYPE_NONE;	///< 今の腕
		float Elapsed = 0.0f;				///< 替わってからの秒数
		int Direction = 1;					///< 回す向き（次 +1・前 -1）
	};

	const FighterManager* m_Fighters = nullptr;
	const ArmManager* m_Arms = nullptr;
	const Match* m_Match = nullptr;
	const SceneCalc* m_Scene = nullptr;
	int m_Slot = 0;
	int m_ArmNames[ARM_TYPE_COUNT] = {}; // 腕の名前の文字画像
	int m_ArmIcons[ARM_TYPE_COUNT] = {}; // 腕のアイコンの画像（素手は -1）
	ARM_FLIP m_ArmFlips[2]; // 左右の名前の切り替え
	float m_EquipPops[2] = { -1.0f, -1.0f }; // 腕を拾ってからの秒数（演出していなければ -1）
	float m_ArmBreaks[2] = { -1.0f, -1.0f }; // 腕が壊れてからの秒数（演出していなければ -1）
	ARM_TYPE m_BrokenTypes[2] = { ARM_TYPE_NONE, ARM_TYPE_NONE }; // 壊れた腕の種類
	int m_LastBreakCounts[2] = {}; // 前のフレームの、腕が壊れた回数
	float m_LastPercent = 0.0f; // 前のフレームの自分の %
	float m_HitShake = 0.0f; // 当たって % が増えたときの、枠の揺れの残り（0〜1）
	int m_LastDurabilities[2] = { -1, -1 }; // 前のフレームの左右の耐久（耐久のない腕・素手は -1）
	float m_LowWarnings[2] = { -1.0f, -1.0f }; // 耐久がわずかになってからの秒数（知らせていなければ -1）
	bool m_Calm = false; // 「光と揺れをおさえる」（オプション）
	float m_Width = 1280.0f;	// この座標での画面の幅
	float m_Height = 720.0f;	// この座標での画面の高さ
	float m_Scale = 1.0f;		// この座標 → ビューポートのピクセルの倍率
	ARM_TUTORIAL_CLIP m_TutorialClips[ARM_TYPE_COUNT] = {}; // 腕ごとの映像の区切り
	int m_TutorialSheets[ARM_TYPE_COUNT] = {}; // 腕ごとの映像のシートの画像（流せない腕は -1）
	int m_HoldLabel = -1; // 「長押し」の文字画像
	ArmTutorialPlayer m_Tutorials[2]; // 左右の映像の再生
	ARM_TYPE m_TutorialTypes[2] = { ARM_TYPE_NONE, ARM_TYPE_NONE }; // 映像の側で見ている、左右の腕
	int m_TutorialBreaks[2] = {}; // 映像の側で見ている、腕が壊れた回数
	ArmTutorialRule m_TutorialRule; // 流してよいかの記録（1試合）
	int m_TutorialLateLimit = ArmTutorialRule::LATE_LIMIT_DEFAULT; // 終盤に同じ腕を流す回数の上限
	InputDeviceCalc m_ButtonDevice; // ボタンの絵の機器
};

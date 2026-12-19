#pragma once


#include "core/dx11.h"
#include "game/arm.h"
#include "game/effect.h"
#include "physics/scenecalc.h"
#include "physics/versuscalc.h"
#include "render/glyphcalc.h"
#include "render/kobannercalc.h"
#include <array>

class Camera;
class FighterManager;
class Match;
class NetSession;
class SessionAddressCalc;
class StrongestCapsule;

/// @file hud.h
/// @brief シーンごとの画面表示（タイトル・試合の HUD・結果のメニュー）
/// @details 数字は 7 セグ、英字は 5×7 ドット（render/number2d.h）。置き場所・大きさ・色は hud.cpp の「調整用の値」。
///          タイトルと結果は半透明のおおいとメニュー、時間切れは TIME UP・スコア・結果への案内を出す

/// @brief シーン・試合・ダミーの状態から画面表示を管理する
class Hud
{
public:

	/// @brief 全スロット分の腕・自分のカメラと試合への参照を受け取り、操作一覧の文字画像を用意する（DX11 の初期化後）
	void Initialize(const Camera& camera, const FighterManager& fighters, int slot, const Match& match, const SceneCalc& scene, const ArmManager* arms);

	/// @brief 画面の外にあるときに矢印を出す、最強カプセルへの参照を受け取る
	/// @param capsule 最強カプセル
	void BindStrongestCapsule(const StrongestCapsule& capsule) { m_StrongestCapsule = &capsule; }

	/// @brief 状態を最初に戻す（参照はそのまま）
	void Reset(void);

	/// @brief % と KO 数の弾み・画面の光を進める（腕の表示は game/visorhud の VisorHud）
	void Update(void);

	/// @brief 自分の画面の大きさを設定する（HUD は 1280×720 を縦横同じ倍率で縮めて当てはめる）
	/// @param width 幅（ピクセル）
	/// @param height 高さ（ピクセル）
	void SetViewSize(float width, float height);

	/// @brief 試合中の自分の画面の HUD を描く（自分のビューポートで、深度テストを切りライトを消してから呼ぶ）
	void Draw(void) const;
	/// @brief 最強カプセルの初登場中に時計と案内を描く
	static void DrawIntro(int seconds, int frame);
	/// @brief デモの終了操作を画面左下に案内する
	static void DrawDemoGuide();

	/// @brief 画面に重ねる白い光を足す（強い当たりのふち。描画だけ）
	/// @param flash 足す強さ
	void AddScreenFlash(const SCREEN_FLASH& flash);

	/// @brief 「光と揺れをおさえる」を設定する（true：画面の光・集中線を弱くし、点滅と文字の震えを止める、false：ふつうに出す）
	/// @param calm おさえるか
	void SetCalm(bool calm) { m_Calm = calm; }

	/// @brief 画面の真ん中に、自分の撃破の「たおした！+1」が出ているか（出ている間は、ほかの真ん中の演出を薄くする）
	/// @return 出ていれば true
	bool IsCenterBusy(void) const { return m_KoBanners.GetCount() > 0; }

	/// @brief 試合中の操作一覧を画面全体の右端の真ん中に描く（画面全体のビューポートで呼ぶ）
	/// @param guide 表示の種類（オフなら何も描かない）
	void DrawControlGuide(CONTROL_GUIDE guide) const;

	/// @brief オンラインのずれ・VS の版の警告を画面左上に描く（画面全体のビューポートで最後に呼ぶ）
	void DrawCornerWarning(const NetSession& net) const;

private:
	void DrawPlayerTag(int slot, float centerX, float y, float digitWidth, float alpha = 1.0f) const;
	void DrawPercent(float percent, float centerX, float y, float digitWidth, float pop) const;
	/// @brief 相手の頭の上に縦に並べる表示（下から %・番号・王冠）の位置（1280×720 の座標）
	struct HEAD_LABEL
	{
		float X;		///< 横の真ん中
		float PercentY;	///< % の上端
		float Top;		///< いちばん上の表示の上端
	};

	bool CalcHeadLabel(int index, HEAD_LABEL* label) const; // 相手の頭の上の表示の位置（カメラの後ろなら false）
	float PushBelowTopHud(float centerX, float top) const; // 頭の上の表示が、時計・KO 数・「1P」と重ならない上端
	float GetSelfTagRight(void) const; // 右上の「1P」の右端
	void DrawFighterPercent(int index) const;
	bool ShowsCrown(int slot) const; // 残り30秒から、KO 数1以上の1位（同点は全員）なら true
	float GetCrownAspect(void) const; // 王冠の画像の横幅÷高さ（読めなければ 1）
	void DrawCrown(int slot, float x, float y, float height, GLYPH_ALIGN align) const; // 王冠をその人の色で描く（y は上端）
	void DrawReticle(void) const; // ハード（黄）・ソフト（緑）ロックで狙う相手を囲むかぎ括弧と距離、狙う相手がいなければ画面の真ん中の十字
	void DrawChargeGauge(float centerX, float centerY) const; // レーザーを溜めている間、レティクルの周りに溜めの輪を出す
	void DrawHoldGauges(void) const; // 長押しのため技を構えている手だけ、自分のキャラの横に括弧の形のためゲージ（色が水色 → 黄 → オレンジ、最大で赤く点滅）を出す
	void DrawGrabPrompt(void) const; // つかまれている間は「ボタン連打！」と抜けるまでのゲージ、つかんでいる間は「TAP! SQUEEZE」を出す
	void DrawStrongestArrow(void) const; // 最強カプセルが画面の外にあるときだけ、画面の端に金色の矢印と距離を出す
	const Camera* m_Camera = nullptr;
	const FighterManager* m_Fighters = nullptr;
	const Match* m_Match = nullptr;
	const SceneCalc* m_Scene = nullptr;
	const ArmManager* m_Arms = nullptr;
	const StrongestCapsule* m_StrongestCapsule = nullptr; // 画面の外のとき矢印を出す最強カプセル
	int m_GuideTexts[7][3] = {}; // 操作一覧の文字画像（hud.cpp の CONTROL_GUIDE_LINES と同じ並び）
	int m_CrownImage = -1; // 1位の王冠の画像（Text2D の番号。読めなければ -1）
	float m_LastPercents[FIGHTER_COUNT] = {}; // 前のフレームの % （増えたら数字を弾ませる）
	float m_PercentPops[FIGHTER_COUNT] = {}; // % の数字の弾みの残り（0〜1）
	int m_LastScore = 0; // 前のフレームの自分の KO 数（増えたら数字を弾ませる）
	float m_ScorePop = 0.0f; // KO 数の弾みの残り（0〜1）
	SCREEN_FLASH m_Flash; // 画面に重ねている白い光・集中線の残り（0〜1）
	void DrawScreenFlash(void) const; // 画面のふち・全体に白い光を重ね、集中線を描く
	void DrawSpeedLines(void) const; // 画面のふちから真ん中へ向かう集中線（場外にした・された瞬間）
	void UpdateKoNotices(float dt); // 撃破の記録を読み、自分が倒したら「たおした！+1」、ほかはお知らせに足す
	void DrawCountdown(void) const; // 試合の始めに、真ん中に「3」「2」「1」「はじめ！」と、その上に案内の言葉を出す
	void DrawKoBanner(void) const; // 自分が場外にしたとき、真ん中に「たおした！+1」と倒した相手を出し、KO 数へ飛ばす
	void DrawKoNotices(void) const; // ほかの人の撃破を、時計の下に「1P が 3P をたおした」と小さく出す
	KoNoticeCalc m_KoBanners; // 自分の撃破の「KO!」（Killer は自分）
	KoNoticeCalc m_KoNotices; // ほかの人の撃破のお知らせ
	int m_SeenKoRecords = 0; // 読んだ撃破の記録の数（FighterManager::GetKoRecordCount と比べる）
	int m_Slot = 0;
	bool m_Calm = false; // 「光と揺れをおさえる」（オプション）
	float m_Width = 1280.0f;	// HUD の座標での画面の幅
	float m_Height = 720.0f;	// HUD の座標での画面の高さ
	float m_Scale = 1.0f;		// HUD の座標 → ビューポートのピクセルの倍率
};

#pragma once

/// @file armtutorialcalc.h
/// @brief 腕を拾ったあとに流す使い方の映像（単押し → 長押し）の、再生の進み方と流してよいかの計算（DirectX・Windows 不使用）
/// @details 映像は腕ごとに1枚のスプライトシート（単押しの区間のコマ → 長押しの区間のコマ）と、コマ数・ボタンのタイミングを書いた文字のファイル。
///          描くのは game/visorhud。仕様は docs/plan/13_腕のチュートリアル映像.md。

#include <string>

/// @brief 1つの区間で、ボタンを押せる回数の上限
static constexpr int ARM_TUTORIAL_PRESS_MAX = 8;

/// @brief 映像の1つの区間（単押しか長押し）
struct ARM_TUTORIAL_SECTION
{
	int Frames = 0;		///< 区間のコマ数
	int PressCount = 0;	///< ボタンを押す回数（1〜ARM_TUTORIAL_PRESS_MAX）
	int Press[ARM_TUTORIAL_PRESS_MAX] = {};		///< 押すコマ（区間の中の番号。前から順に。長押しを溜めの途中から撮ったときは 0）
	int Release[ARM_TUTORIAL_PRESS_MAX] = {};	///< 離すコマ（区間の中の番号。同じ回の Press より後で、次の回の Press 以下）
	int Repeat = 0;		///< 区間を流す回数（1〜ARM_TUTORIAL_REPEAT_MAX。0 は .txt に書いていない＝流す側が決める）
};

/// @brief 1つの区間をくり返す回数の上限
static constexpr int ARM_TUTORIAL_REPEAT_MAX = 8;

/// @brief 映像の素材の決まり（スプライトシートと一緒に置く .txt の中身）
struct ARM_TUTORIAL_CLIP
{
	int FrameWidth = 0;		///< 1コマの幅（ピクセル）
	int FrameHeight = 0;	///< 1コマの高さ（ピクセル）
	int Columns = 0;		///< シートの横に並べたコマの数
	int Fps = 0;			///< 1秒あたりのコマ数
	ARM_TUTORIAL_SECTION Tap;	///< 単押しの区間（シートの先頭から）
	ARM_TUTORIAL_SECTION Hold;	///< 長押しの区間（単押しの区間のすぐ後から）
	int SeparatorFrames = 0;	///< くり返すとき、あいだに挟む塗りつぶしのコマの数（.txt には書かない。流す側が決める）
	bool WaitForReveal = false;	///< 出始めのマスクが開ききるまで、単押しの1コマ目で止めておくか（true：止める、false：マスク中も進める。流す側が決める）
	int SwitchFrames = 0;		///< 単押し → 長押しの切り替えで挟む塗りつぶしのコマの数（0 なら挟まず、上書きもしない。流す側が決める）
	int HoldStillFrames = 0;	///< 切り替えが終わったあと、長押しの1コマ目で止めておくコマの数（流す側が決める）
	bool SwitchFill = true;		///< 切り替え・くり返しのあいだを黒くするか（true：塗りつぶしと上書き、false：黒くしない。
								///< 切り替えは同じ長さのクロスフェード、くり返しは最後のコマと1コマ目で HoldStillFrames コマずつ止める。流す側が決める）
	bool RepeatLikeSwitch = false;	///< くり返しのあいだも切り替えと同じ見せ方（塗りつぶしの上書き → 塗りつぶし → 1コマ目の上書き → 止める）にするか
									///< （true：そうする。単押しは上から、長押しは下から上書きする／false：SeparatorFrames コマの塗りつぶしだけ。流す側が決める）
};

/// @brief 素材の .txt を読む
/// @details 1行に「名前 値」。# から後ろはコメント。名前は frame_width・frame_height・columns・fps・tap_frames・hold_frames と、
///          押す・離すのコマを並べる tap_press・tap_release・hold_press・hold_release（例：tap_press 3 9 15）。
///          tap_repeat・hold_repeat（その区間を流す回数）は書かなくてもよい（書かなければ Repeat は 0）。
/// @param text ファイルの中身
/// @param clip 読んだ値を入れる先（読めなかったときは中身を使わない）
/// @return すべての名前がそろい、コマ数とタイミングの並びが正しければ true
bool ArmTutorialCalcParseClip(const std::string& text, ARM_TUTORIAL_CLIP& clip);

/// @brief 区間が短いとき、何回流せば決めた秒数に届くかを求める（あいだの塗りつぶしのコマも数える）
/// @param frames 区間のコマ数
/// @param fps 1秒あたりのコマ数
/// @param separatorFrames くり返すあいだに挟むコマの数
/// @param minSeconds 少なくともこの秒数は見せる
/// @return 回数（1〜ARM_TUTORIAL_REPEAT_MAX。1回で届くなら 1）
int ArmTutorialCalcRepeatCount(int frames, int fps, int separatorFrames, float minSeconds);

/// @brief 再生の段階
enum ARM_TUTORIAL_PHASE
{
	ARM_TUTORIAL_PHASE_NONE,	///< 流していない
	ARM_TUTORIAL_PHASE_WAIT,	///< 拾った瞬間の演出が終わるのを待っている（まだ見せない）
	ARM_TUTORIAL_PHASE_TAP,		///< 単押しの区間を流している
	ARM_TUTORIAL_PHASE_HOLD,	///< 長押しの区間を流している
	ARM_TUTORIAL_PHASE_FADE,	///< 長押しの最後のコマのまま、薄くして消している
};

/// @brief 描くときに使う、今の再生の様子
struct ARM_TUTORIAL_VIEW
{
	bool Visible = false;		///< 映像を出すか
	bool Hold = false;			///< 長押しの区間か（false なら単押しの区間）
	int SheetFrame = 0;			///< シートの何コマ目を出すか（0 から。単押しの区間の先頭が 0）
	bool Separator = false;		///< 塗りつぶしのコマか（くり返しのあいだ・切り替え。true なら SheetFrame の代わりに塗りつぶす）
	float Wipe = 0.0f;			///< 上書きしている割合（0：上書きなし〜1：全部。切り替え・くり返しのあいだだけ）
	bool WipeFromTop = false;	///< 上から下へ上書きするか（true：上から（単押しのくり返し）、false：下から）
	bool WipeSeparator = false;	///< 上書きするのが塗りつぶしか（true：塗りつぶし、false：WipeSheetFrame のコマ）
	int WipeSheetFrame = 0;		///< 上書きするシートのコマ（WipeSeparator が false のとき）
	float Blend = 0.0f;			///< クロスフェードで BlendSheetFrame を重ねる割合（0：重ねない〜1：全部。黒くしない切り替えの間だけ）
	int BlendSheetFrame = 0;	///< クロスフェードで重ねるシートのコマ
	bool Pressed = false;		///< ボタンを押している絵にするか
	float HoldCharge = 0.0f;	///< 長押しのためのゲージ（0〜1。長押しの区間の1回目に押している間だけ増える。くり返すたびに 0 から）
	float Reveal = 0.0f;		///< 出始めのマスクの開き具合（0：見えない〜1：全部見える）
	float Alpha = 0.0f;			///< 不透明度の倍率（0〜1。消えるときに下がる）
};

/// @brief 1つの手の映像の再生（拾った演出を待つ → 単押し（Repeat 回）→ 長押し（Repeat 回）→ フェード）
/// @details 区間の Repeat が 2 以上なら、あいだに SeparatorFrames コマの塗りつぶしを挟んでくり返す（Repeat が 0 なら 1 回）。
///          WaitForReveal なら、出始めのマスクが開ききるまで単押しの1コマ目で止める。
///          SwitchFrames が 1 以上なら、単押し → 長押しの切り替えで、塗りつぶしが下から上へ上書きし（SWITCH_WIPE_SECONDS）、
///          SwitchFrames コマのあと長押しの1コマ目が下から上へ上書きし、HoldStillFrames コマ止めてから進める。
///          RepeatLikeSwitch なら、くり返しのあいだも同じ見せ方にする（単押しは上から、長押しは下から上書き）。
///          SwitchFill が false なら黒くせず、切り替えは同じ長さのクロスフェード、くり返しは最後のコマと1コマ目で止めるだけにする。
class ArmTutorialPlayer
{
public:
	/// @brief 再生を始める（前の再生は捨てる）
	/// @param clip 映像の素材の決まり
	/// @param waitSeconds 見せ始めるまで待つ秒数（拾った瞬間の演出の長さ）
	void Start(const ARM_TUTORIAL_CLIP& clip, float waitSeconds);

	/// @brief 再生をやめて消す（すぐに見えなくなる）
	void Stop();

	/// @brief 時間を進める（ポーズ中などは呼ばない）
	/// @param dt 進める秒数
	void Step(float dt);

	/// @brief 今の段階を取得する
	ARM_TUTORIAL_PHASE GetPhase() const { return m_Phase; }

	/// @brief 流しているか（待っている間も含む）
	/// @return 流していれば true
	bool IsPlaying() const { return m_Phase != ARM_TUTORIAL_PHASE_NONE; }

	/// @brief 描くときに使う今の様子を取得する
	ARM_TUTORIAL_VIEW GetView() const;

	/// @brief 出始めのマスクが開ききるまでの秒数
	static constexpr float REVEAL_SECONDS = 0.15f;
	/// @brief 長押しの区間が終わってから消えきるまでの秒数
	static constexpr float FADE_SECONDS = 0.3f;
	/// @brief 単押し → 長押しの切り替えで、下から上へ上書きするのにかける秒数
	static constexpr float SWITCH_WIPE_SECONDS = 0.08f;

private:
	float GetTapLead() const;	// 単押しの区間の前に、1コマ目で止めておく秒数（マスクが開くまで）
	float GetHoldLead() const;	// 長押しの区間の前の、切り替え（塗りつぶし・上書き・止める）の秒数
	float GetSwitchSeconds() const; // 切り替えの見せ方（塗りつぶし・上書き・止める）の秒数（SwitchFrames が 0 なら 0）
	float GetGapSeconds() const;	// くり返しのあいだの秒数
	float GetSectionSeconds(const ARM_TUTORIAL_SECTION& section) const; // くり返しも含めた区間の秒数
	void SetSwitchView(ARM_TUTORIAL_VIEW& view, float time, int fromFrame, int toFrame, bool fromTop) const; // 切り替えの見せ方の、time 秒目の様子
	ARM_TUTORIAL_CLIP m_Clip;
	ARM_TUTORIAL_PHASE m_Phase = ARM_TUTORIAL_PHASE_NONE;
	float m_Time = 0.0f;		// 今の段階に入ってからの秒数
	float m_Shown = 0.0f;		// 見せ始めてからの秒数（マスクを開くのに使う）
};

/// @brief 1人の、1試合の中で映像を流してよいかを決める記録
class ArmTutorialRule
{
public:
	/// @brief 腕の種類の数の上限（ゲームの ARM_TYPE の数より大きくしておく）
	static constexpr int TYPE_MAX = 16;
	/// @brief 残りがこの秒数以下になったら、新しく流さない（時間切れの警告音が鳴り始める秒。game/battlese.cpp の TIME_WARN_SECONDS）
	static constexpr int CUTOFF_SECONDS = 10;
	/// @brief 終盤の上限回数の、はじめの値
	static constexpr int LATE_LIMIT_DEFAULT = 2;
	/// @brief 終盤の上限回数の最大（0〜この値をオプションで選ぶ）
	static constexpr int LATE_LIMIT_MAX = 4;

	/// @brief 試合の始めに、流した回数とボタンを押した記録を消す
	void Reset();

	/// @brief 新しく流してよいか調べる
	/// @param type 腕の種類（0〜TYPE_MAX-1）
	/// @param exempt 終盤の上限を数えない腕か（true：最強アーム、false：ほかの腕）
	/// @param remainingSeconds 試合の残り秒数（画面に出す切り上げの秒）
	/// @param late 終盤（最強カプセルが出る残り秒数を過ぎた GAME）か（true：終盤、false：それより前か、GAME でない）
	/// @param lateLimit 終盤に、同じ腕を流してよい試合全体の回数（0〜LATE_LIMIT_MAX）
	/// @return 流してよければ true
	bool CanStart(int type, bool exempt, int remainingSeconds, bool late, int lateLimit) const;

	/// @brief 流し始めたことを数える
	/// @param type 腕の種類
	void RecordStart(int type);

	/// @brief 映像を流している間にその手のボタンを押したことを記録する（この試合ではその腕を次から流さない）
	/// @param type 腕の種類
	void RecordPressed(int type);

	/// @brief この試合で流し始めた回数を取得する
	/// @param type 腕の種類
	int GetStartCount(int type) const;

private:
	int m_Starts[TYPE_MAX] = {};		// 流し始めた回数
	bool m_Pressed[TYPE_MAX] = {};		// 流している間にボタンを押したか
};

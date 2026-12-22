#include <SDKDDKVer.h>
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <mmsystem.h>
#include <imm.h>
#include <stdio.h>
#include <math.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "core/debugwindow.h"
#include "core/dx11.h"
#include "core/errorbox.h"
#include "core/framestats.h"
#include "core/gametime.h"
#include "core/main.h"
#include "core/shader.h"
#include "audio/se.h"
#include "audio/sound.h"
#include "input/action.h"
#include "input/aitestcalc.h"
#include "input/keyboard.h"
#include "input/mouse.h"
#include "input/pad.h"
#include "game/game.h"
#include "render/number2d.h"
#include "render/shape.h"
#include "render/model.h"
#include "generated/sourceid.h" // ビルドの前に tools/make-sourceid.ps1 が中間フォルダに作る（SOURCE_ID）

#pragma comment (lib, "winmm.lib")
#pragma comment (lib, "imm32.lib")


/*------------------------------------------------------------------------------
	ウィンドウ情報
------------------------------------------------------------------------------*/
static constexpr char WINDOW_CLASS[] = "Proto1"; // メインウィンドウクラス名
static constexpr char TITLE[] = "ブラキオンファイト"; // タイトルバーのテキスト（ゲームの名前）
// 最大化できる枠ありのウィンドウ（No.83。描くのは 1280×720 のまま、Present がウィンドウいっぱいに引き伸ばす）。
static constexpr DWORD WINDOW_STYLE = WS_OVERLAPPEDWINDOW;
// AI テストモードのウィンドウ：大きさを変えられない（保存する画面をいつも 1280×720 にする）
static constexpr DWORD AI_TEST_WINDOW_STYLE = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
static constexpr char AI_TEST_LOG_NAME[] = "ai-test.log";	// AI テストのログ（出力のフォルダに作る）
static constexpr char AI_TEST_ARGUMENT_LOG[] = "Proto1_ai-test.log";	// 起動引数の間違いを書くログ（%TEMP% に作る）

// 振動をオンにしたときに知らせる短い振動（強さ 0〜1・秒）
static constexpr float RUMBLE_ON_NOTICE_STRENGTH = 1.0f;
static constexpr float RUMBLE_ON_NOTICE_SECONDS = 0.3f;


/*------------------------------------------------------------------------------
	ウィンドウプロシージャ プロトタイプ宣言
------------------------------------------------------------------------------*/
LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

static Game g_Game;

static DWORD g_Fps = 0;	// 直近1秒の FPS
static FRAME_STATS_RESULT g_FrameStats{}; // 直近1秒の最大間隔・平均処理時間・カクつき
static uint64_t g_Progress = 0; // 直近1秒に通信の入力で進んだフレーム数
static HWND g_MainWindow = nullptr;
static bool g_Fullscreen = false;
static bool g_FullscreenEnterDown = false; // Alt+Enter の Enter を決定操作へ渡さない
static RECT g_WindowRect{}; // 全画面にする直前の枠ありウィンドウの位置と大きさ
static DWORD g_WindowStyle = WINDOW_STYLE; // 枠ありのときのウィンドウのスタイル（AI テストは大きさを変えられない）
static bool g_NoInput = false;	// 人の入力を受け取らない（--no-input・PROTO1_NO_INPUT=1・--ai-test）
static bool g_AiTest = false;	// AI テストモード（--ai-test。手順のファイルの操作で動かし、画面を PNG に保存する）
static AiTestCalc g_AiTestCalc;	// AI テストの手順
static std::string g_AiTestOutDir;	// AI テストの画像とログを書くフォルダ
static std::vector<std::string> g_AiTestShots;	// このフレームを描いたあとに保存する画像の名前
static bool g_AiTestQuit = false;	// このフレームを描いたら終わるか
static bool g_AiTestFailed = false;	// 画像を保存できなかったか（終わるときの戻り値を 1 にする）
static int g_AiTestFrame = 0;	// AI テストで進めたフレーム数（ログに書く）
#ifdef _DEBUG
static std::string g_ArmFilmSetup;	// 腕のチュートリアル映像の撮影モードの設定（--arm-film。Debug だけ。src/game/armfilm.h）
#endif
static bool g_MouseFree = false; // Tab で、試合中もカーソルを出しているか（試合の外へ出たら戻す）

/// @brief 全画面を設定する（true：今いるモニター全体、false：保存した枠ありの位置と大きさ）
static void SetFullscreen(HWND hWnd, bool fullscreen)
{
	if (g_Fullscreen == fullscreen) return;
	if (fullscreen) {
		MONITORINFO monitor{};
		monitor.cbSize = sizeof(monitor);
		if (!GetMonitorInfo(MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST), &monitor)
			|| !GetWindowRect(hWnd, &g_WindowRect)) return;
		g_Fullscreen = true;
		SetWindowLongPtr(hWnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
		const RECT& rect = monitor.rcMonitor;
		SetWindowPos(hWnd, HWND_TOP, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, SWP_FRAMECHANGED);
	}
	else {
		g_Fullscreen = false;
		SetWindowLongPtr(hWnd, GWL_STYLE, g_WindowStyle | WS_VISIBLE);
		SetWindowPos(hWnd, HWND_TOP, g_WindowRect.left, g_WindowRect.top,
			g_WindowRect.right - g_WindowRect.left, g_WindowRect.bottom - g_WindowRect.top, SWP_FRAMECHANGED);
	}
	g_Game.SetFullscreen(g_Fullscreen);
}

static int GetEquipSlot()
{
	const NetSession& net = g_Game.GetNetSession();
	return net.IsOnline() ? (net.GetLocalSlot() < 0 ? 0 : net.GetLocalSlot()) : ActionGetEquipPlayer();
}

/// タイトルバーに FPS・装備・振動のオン・オフを出す（残り時間・得点は画面に出す。hud.cpp）
static void RefreshTitle(HWND hWnd)
{
	char title[1024];
	const int equipPlayer = GetEquipSlot();
	const NetSession& net = g_Game.GetNetSession();
	const int mode = ActionGetEquipMode(net.IsOnline() ? ActionGetEquipPlayer() : equipPlayer);
	const ArmManager& arms = g_Game.GetArms(equipPlayer);
	const std::string progress = net.IsOnline() ? " 進行: " + std::to_string(g_Progress) + "/s" : "";
	char modeText[96] = "";
	if (mode >= 0) {
		sprintf_s(modeText, "  [%s腕を切り替え中：%d段目 数字キー 1-9,0（Q / E で次の段）]",
			ActionCalcEquipModeHand(mode) == 0 ? "左" : "右", ActionCalcEquipModePage(mode) + 1);
	}
	sprintf_s(title, "%s%s  FPS: %lu（最大 %.0fms・処理 %.1fms・カクつき %d）%s  %dP%s 左：%s 右：%s%s  振動: %s（SHARE / V） %s", TITLE, net.GetDesyncText().c_str(),
		g_Fps, g_FrameStats.MaxIntervalMs, g_FrameStats.AverageWorkMs, g_FrameStats.HitchCount, progress.c_str(),
		equipPlayer + 1, net.IsOnline() ? "" : "（F1-F4）", ArmGetName(arms.GetType(0)), ArmGetName(arms.GetType(1)),
		modeText,
		PadIsRumbleEnabled() ? "オン" : "オフ", net.GetStatusText().c_str());
	// 人の入力を受け取らないときは、操作できない理由が分かるように出す
	if (g_AiTest) strcat_s(title, "  [AI テスト：入力なし]");
	else if (g_NoInput) strcat_s(title, "  [入力なし（--no-input）]");
	SetWindowText(hWnd, title);

	// デバッグ用ウィンドウには、通信の状態を中心に情報だけを行に分けて出す（数値の変更はオプションの画面）。
	std::ostringstream info;
	const std::string status = net.GetStatusText();
	const std::string desync = net.GetDesyncText();
	info << "【通信】\r\n";
	info << "状態：" << (net.IsOnline() ? (net.IsRunning() ? "オンライン（対戦中）" : "オンライン（待機中）") : "オフライン") << "\r\n";
	if (!status.empty()) info << "詳細：" << status << "\r\n";
	if (net.IsOnline()) {
		info << "進行：" << g_Progress << " フレーム/秒（60 に近いほど通信が追いついている）\r\n";
		info << "ずれ：" << (desync.empty() ? "なし" : desync) << "\r\n";
	}
	if (net.IsHost()) info << "ホストの IP：" << net.GetAddresses() << "\r\n";
	char frame[160];
	sprintf_s(frame, "FPS：%lu（最大 %.0fms・処理 %.1fms・カクつき %d）", g_Fps, g_FrameStats.MaxIntervalMs, g_FrameStats.AverageWorkMs, g_FrameStats.HitchCount);
	info << "\r\n【動作】\r\n" << frame << "\r\n";
	info << "\r\n【操作】\r\n" << equipPlayer + 1 << "P" << (net.IsOnline() ? "" : "（F1-F4）")
		<< "　左：" << ArmGetName(arms.GetType(0)) << "　右：" << ArmGetName(arms.GetType(1)) << modeText << "\r\n";
	info << "振動：" << (PadIsRumbleEnabled() ? "オン" : "オフ") << "（SHARE / V）\r\n";
	DebugWindowSetText(info.str().c_str());
}

/// 起動引数を空白で分ける（"…" で囲んだ所は空白を含めて1つにする）
static std::vector<std::string> SplitArguments(const char* line)
{
	std::vector<std::string> words;
	std::string word;
	bool quoted = false, hasWord = false;
	for (const char* c = line; *c != '\0'; ++c) {
		if (*c == '"') { quoted = !quoted; hasWord = true; }
		else if ((*c == ' ' || *c == '\t') && !quoted) {
			if (hasWord) words.push_back(word);
			word.clear();
			hasWord = false;
		}
		else { word += *c; hasWord = true; }
	}
	if (hasWord) words.push_back(word);
	return words;
}

/// 環境変数が "1" か
static bool IsEnvironmentOn(const char* name)
{
	char value[8] = "";
	return GetEnvironmentVariableA(name, value, sizeof(value)) > 0 && strcmp(value, "1") == 0;
}

/// パスのフォルダの部分（最後の \ か / の前。なければ "."）
static std::string FolderOf(const std::string& path)
{
	const size_t slash = path.find_last_of("\\/");
	return slash == std::string::npos ? std::string(".") : path.substr(0, slash);
}

/// AI テストの手順のファイルを読む（UTF-8 の BOM は取りのぞく）
static bool LoadAiTestScript(const std::string& path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file) {
		ErrorBoxLog("エラー：手順のファイルを開けません：" + path);
		return false;
	}
	std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	if (text.size() >= 3 && text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
	std::string error;
	if (!g_AiTestCalc.Load(text, error)) {
		ErrorBoxLog("エラー：手順のファイルの " + error);
		return false;
	}
	ErrorBoxLog("始まり：" + path);
	return true;
}

/// マウスのロック（カーソルを隠して閉じ込め、移動量で視界を回す）を、今の場面で決める（毎フレーム、MouseUpdate の前）
static void UpdateMouseLock(void)
{
	const bool inMatch = g_Game.IsKeyboardInMatch();
	// Tab で試合中にカーソルを出す・戻す。試合の外へ出たら（メニュー・ポーズ・結果）、次の試合はまた取る
	if (!inMatch) g_MouseFree = false;
	else if (KeyboardIsTrigger(VK_TAB)) g_MouseFree = !g_MouseFree;
	const bool active = GetActiveWindow() == g_MainWindow && !IsIconic(g_MainWindow);
	// 人の入力を止めているときは、mouse.cpp の中でも取らない
	MouseSetLock(!g_NoInput && inMatch && !g_MouseFree && active);
}

bool Initialize(HWND hWnd, const NET_OPTIONS& options);
void Finalize(void);
void Update(void);
void Draw(void);


int APIENTRY WinMain(_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ LPSTR lpCmdLine, _In_ int nCmdShow)
{
	UNREFERENCED_PARAMETER(hPrevInstance);
#ifdef _M_X64
	// sinf などが CPU によって FMA3 の計算に切り替わると、PC ごとに結果が少しずれる（オンラインの DESYNC）。
	// どの CPU でも同じ計算にそろえる。
	_set_FMA3_enable(0);
#endif
	SessionCalcSetProgram(SOURCE_ID);
	// 起動は最大化したウィンドウ。--windowed は 1280×720 のウィンドウ、--fullscreen は枠なし全画面（No.83）。
	bool windowed = false;
	bool fullscreen = false;
	bool debugWindow = false;
#if defined(_DEBUG)
	debugWindow = true;
#endif
	// 表示・入力・AI テストの引数はここで取りのぞき、通信の設定へ混ぜない。
	// --no-input：人のマウス・キーボード・パッドを使わず、音も出さない（--sound で鳴らす）。環境変数 PROTO1_NO_INPUT=1 でも同じ。
	// --ai-test <手順のファイル> [--ai-test-out <フォルダ>]：AI テストモード（docs/dev/04_画面確認の方法.md）。
	bool noInput = IsEnvironmentOn("PROTO1_NO_INPUT");
	bool sound = IsEnvironmentOn("PROTO1_NO_INPUT_SOUND");
	bool argumentError = false;
	std::string aiTestScript, aiTestOut, netArguments;
	const std::vector<std::string> words = SplitArguments(lpCmdLine);
	for (size_t i = 0; i < words.size(); ++i) {
		const std::string& word = words[i];
		if (word == "--windowed") windowed = true;
		else if (word == "--fullscreen") fullscreen = true;
		else if (word == "--debugwindow") debugWindow = true;
		else if (word == "--no-input") noInput = true;
		else if (word == "--sound") sound = true;
#ifdef _DEBUG
		// --arm-film "<設定>"：腕のチュートリアル映像の撮影モード（Debug だけ。--ai-test と一緒に使う）。Release では通信の引数の間違いになる。
		else if (word == "--arm-film") {
			if (i + 1 >= words.size() || words[i + 1].empty() || words[i + 1].compare(0, 2, "--") == 0) argumentError = true;
			else g_ArmFilmSetup = words[++i];
		}
#endif
		else if (word == "--ai-test" || word == "--ai-test-out") {
			g_AiTest = true;
			if (i + 1 >= words.size() || words[i + 1].empty() || words[i + 1].compare(0, 2, "--") == 0) argumentError = true;
			else (word == "--ai-test" ? aiTestScript : aiTestOut) = words[++i];
		}
		else netArguments += word + " ";
	}
	if (g_AiTest) {
		// AI テスト：メッセージボックスを出さず、ログに書く（出すとウィンドウが前に出て、テストも止まる）
		noInput = true;
		windowed = true;
		fullscreen = false;
		debugWindow = false;
		g_WindowStyle = AI_TEST_WINDOW_STYLE;
		if (aiTestScript.empty()) argumentError = true;
		if (argumentError) {
			char temp[MAX_PATH] = "";
			GetTempPathA(MAX_PATH, temp);
			ErrorBoxSetLogPath(std::string(temp) + AI_TEST_ARGUMENT_LOG);
		}
		else {
			g_AiTestOutDir = aiTestOut.empty() ? FolderOf(aiTestScript) : aiTestOut;
			CreateDirectoryA(g_AiTestOutDir.c_str(), nullptr);	// 既にあれば何もしない
			ErrorBoxSetLogPath(g_AiTestOutDir + "\\" + AI_TEST_LOG_NAME);
		}
	}
	g_NoInput = noInput;
	NET_OPTIONS options;
	if (argumentError || !SessionCalcParseOptions(netArguments, options)) {
		ErrorBoxShow(nullptr, "起動引数を確認してください。\n--host [--delay 0-120]\n--join <IPv4>\n--windowed：1280x720 のウィンドウで起動\n--fullscreen：枠なし全画面で起動\n--debugwindow：デバッグ情報を別ウィンドウに表示\n--no-input：人のマウス・キーボード・パッドを使わない（音も出さない。--sound で鳴らす）\n--ai-test <手順のファイル> [--ai-test-out <フォルダ>]：AI テストモード\n通信の指定なし：モード選択（表示の引数は併用できます）", TITLE);
		ErrorBoxFinalize();
		return -1;
	}
	if (g_AiTest && !LoadAiTestScript(aiTestScript)) {
		ErrorBoxFinalize();
		return -1;
	}
	// 人の入力を止める設定は、入力の部品の中で守る（呼ぶ側が忘れても漏れない）。パッドは PadInitialize の前に決める。
	KeyboardSetBlocked(noInput);
	MouseSetBlocked(noInput);
	PadSetBlocked(noInput);
	SoundSetMuted(noInput && !sound);

	int a = 1;
	int b = 2;
	int c = 0;
	c = a + b;

	/* ウィンドウクラスの登録 */
	WNDCLASSEX wcex{};
	wcex.cbSize = sizeof(WNDCLASSEX);
	wcex.lpfnWndProc = WndProc;
	wcex.hInstance = hInstance;
	wcex.hIcon = LoadIcon(hInstance, IDI_APPLICATION);
	wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wcex.hbrBackground = NULL;
	wcex.lpszMenuName = nullptr; // メニューは作らない
	wcex.lpszClassName = WINDOW_CLASS;
	wcex.hIconSm = LoadIcon(wcex.hInstance, IDI_APPLICATION);
	RegisterClassEx(&wcex);

	// これがスズキヨシアキの変更部分 v(^o^)v

	// クライアント領域のサイズを持った矩形 (左からleft, top, right, bottom)
	RECT windowRect = { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT };
	// ウィンドウのスタイル
	const DWORD windowStyle = g_WindowStyle;
	// 指定したクライアント領域を確保するために新たな矩形座標を計算
	AdjustWindowRect(&windowRect, windowStyle, FALSE);

	// 新たなWindowの矩形座標から幅と高さを算出
	int windowWidth = windowRect.right - windowRect.left;
	int windowHeight = windowRect.bottom - windowRect.top;

	/* メインウィンドウの作成 */
	HWND hWnd = CreateWindow(WINDOW_CLASS, TITLE, windowStyle,
		CW_USEDEFAULT, CW_USEDEFAULT, windowWidth, windowHeight, nullptr, nullptr, hInstance, nullptr);
	if (hWnd == nullptr) return -1;
	g_MainWindow = hWnd;
	// 文字入力をしないゲームでは IME を外し、Q / E や数字を通常のキーとして受け取る。
	ImmAssociateContext(hWnd, nullptr);

	//kokonihenkou
	//初期化処理（失敗したら後片付けをして終了する）
	if (!Initialize(hWnd, options)) {
		Finalize();
		return -1;
	}


	SetFullscreen(hWnd, fullscreen);
	if (debugWindow && !DebugWindowInitialize(hWnd)) {
		ErrorBoxShow(hWnd, "デバッグ用ウィンドウの作成に失敗しました", TITLE);
		Finalize();
		DestroyWindow(hWnd);
		return -1;
	}
	RefreshTitle(hWnd);
	if (g_AiTest) {
		// 前に出さず、選ばれた状態にもしない。いちばん後ろへ回して、人の作業中のウィンドウを覆わない
		ShowWindow(hWnd, SW_SHOWNOACTIVATE);
		SetWindowPos(hWnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
	}
	else if (g_NoInput) ShowWindow(hWnd, SW_SHOWNOACTIVATE);	// 操作を受け付けないので前に出さない（最大化すると前に出るので、最大化もしない）
	else ShowWindow(hWnd, fullscreen || windowed ? nCmdShow : SW_SHOWMAXIMIZED);
	UpdateWindow(hWnd);

	// 時間計測用
	DWORD dwExecLastTime;
	DWORD dwFPSLastTime;
	DWORD dwCurrentTime;
	DWORD dwFrameCount;

	// フレームカウント初期化
	timeBeginPeriod(1);	// 分解能を設定
	dwExecLastTime = dwFPSLastTime = timeGetTime();	// システム時刻をミリ秒単位で取得
	dwCurrentTime = dwFrameCount = 0;
	uint64_t advancedLast = 0;
	FRAME_STATS frameStats{};
	LARGE_INTEGER counterFrequency{}, previousFrameStart{};
	QueryPerformanceFrequency(&counterFrequency);
	const double counterToMs = 1000.0 / static_cast<double>(counterFrequency.QuadPart);
	bool hasPreviousFrame = false;

	// 1フレームの長さ（ミリ秒）。17・17・16 を繰り返すと、3フレームで50ミリ秒＝ちょうど1秒に60回になる
	const DWORD FRAME_TIME[3] = { 17, 17, 16 };
	int frameIndex = 0;

	/* メッセージループ */
	MSG msg{};	// 最初の判定で中身が未設定にならないよう0で初期化
	do {
		// 来ているウィンドウメッセージを全部処理する
		// （1回に1つずつだと、マウスの移動（WM_INPUT）がたくさん来たときにフレームが遅れる）
		while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
			if (msg.message == WM_QUIT) {
				break;
			}
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		if (msg.message == WM_QUIT) {
			break;
		}

		dwCurrentTime = timeGetTime();				// システム時刻を取得

		if ((dwCurrentTime - dwFPSLastTime) >= 1000)	// 1秒ごとに実行
		{
			// FPS（1秒間に何回 Update・Draw したか）をタイトルバーに出す
			DWORD elapsed = dwCurrentTime - dwFPSLastTime;	// 1000ミリ秒ちょうどより少し長いので、四捨五入して表示する
			g_Fps = (dwFrameCount * 1000 + elapsed / 2) / elapsed;
			g_FrameStats = FrameStatsTake(frameStats);
			const uint64_t advanced = g_Game.GetNetSession().GetAdvancedFrames();
			g_Progress = ((advanced - advancedLast) * 1000 + elapsed / 2) / elapsed;
			advancedLast = advanced;
			RefreshTitle(hWnd);

			dwFPSLastTime = dwCurrentTime;				// FPSを測定した時刻を保存
			dwFrameCount = 0;							// カウントをクリア
		}

		if ((dwCurrentTime - dwExecLastTime) >= FRAME_TIME[frameIndex])	// 1/60秒ごとに実行
		{
			// 次のフレームの予定時刻（今の時刻ではなく予定時刻から進めるので、Sleep の寝すぎでずれていかない）
			dwExecLastTime += FRAME_TIME[frameIndex];
			frameIndex = (frameIndex + 1) % 3;
			const bool restartFrame = (dwCurrentTime - dwExecLastTime) >= 100;
			if (restartFrame) {
				dwExecLastTime = dwCurrentTime;	// 大きく遅れたとき（ウィンドウをつかんで動かしていた など）は追いつこうとせず仕切り直す
			}

			const int oldEquipPlayer = GetEquipSlot();
			const ARM_TYPE oldLeft = g_Game.GetArms(oldEquipPlayer).GetType(0);
			const ARM_TYPE oldRight = g_Game.GetArms(oldEquipPlayer).GetType(1);
			const int oldMode = ActionGetEquipMode(g_Game.GetNetSession().IsOnline() ? ActionGetEquipPlayer() : oldEquipPlayer);
			LARGE_INTEGER frameStart{};
			QueryPerformanceCounter(&frameStart);
			const float intervalMs = hasPreviousFrame && !restartFrame
				? static_cast<float>((frameStart.QuadPart - previousFrameStart.QuadPart) * counterToMs) : 0.0f;
			previousFrameStart = frameStart;
			hasPreviousFrame = true;
			Update();			// 更新処理
			const int equipPlayer = GetEquipSlot();
			if (oldLeft != g_Game.GetArms(equipPlayer).GetType(0) || oldRight != g_Game.GetArms(equipPlayer).GetType(1)
				|| oldEquipPlayer != equipPlayer
				|| oldMode != ActionGetEquipMode(g_Game.GetNetSession().IsOnline() ? ActionGetEquipPlayer() : equipPlayer)) RefreshTitle(hWnd);
			Draw();				// 描画処理
			// AI テスト：描き終わった画面を保存する（Present の前。ウィンドウが隠れていても描いたそのまま）
			for (const std::string& name : g_AiTestShots) {
				const std::string path = g_AiTestOutDir + "\\" + name + ".png";
				const bool saved = DirectXSaveBackBuffer(path.c_str());
				if (!saved) g_AiTestFailed = true;
				ErrorBoxLog(std::string(saved ? "画像：" : "エラー：画像を保存できません：") + path
					+ "（" + std::to_string(g_AiTestFrame) + " フレーム目）");
			}
			g_AiTestShots.clear();
			LARGE_INTEGER workEnd{};
			QueryPerformanceCounter(&workEnd);
			const float workMs = static_cast<float>((workEnd.QuadPart - frameStart.QuadPart) * counterToMs);
			FrameStatsAdd(frameStats, intervalMs, workMs);
			Present(); // 垂直同期の待ちは処理時間に含めない（フレーム間隔には含まれる）
			if (g_AiTestQuit) {
				g_AiTestQuit = false;
				ErrorBoxLog("終わり：" + std::to_string(g_AiTestFrame) + " フレーム" + (g_AiTestFailed ? "（エラーあり）" : ""));
				DestroyWindow(hWnd);	// 終了の確認は出さない
			}

			dwFrameCount++;		// 処理回数のカウントを加算
		}
		else
		{
			// 次のフレームまで少し休む（休まずに回り続けると、CPU を1コアまるごと使ってしまう）
			g_Game.PollNetwork();
			Sleep(1);
		}
	} while (msg.message != WM_QUIT);


	//終了処理
	Finalize();
	ErrorBoxFinalize();


	return g_AiTestFailed ? 1 : (int)msg.wParam;
}


/*------------------------------------------------------------------------------
	ウィンドウプロシージャ
------------------------------------------------------------------------------*/
LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
	case WM_SIZE: // 最大化・引っぱり・全画面の切り替え：大きさを読み直して黒い帯を付け直す（No.84）
		if (wParam != SIZE_MINIMIZED) DirectXResize(hWnd, LOWORD(lParam), HIWORD(lParam));
		MouseRefreshClip();	// カーソルを閉じ込める範囲を、新しい大きさで取り直す
		break;

	case WM_MOVE: // ウィンドウを動かした：カーソルを閉じ込める範囲を取り直す
		MouseRefreshClip();
		break;

	case WM_MOUSEACTIVATE: // AI テストのウィンドウは、人がクリックしても選ばれた状態にしない
		if (g_AiTest) return MA_NOACTIVATE;
		return DefWindowProc(hWnd, uMsg, wParam, lParam);

	case WM_DESTROY: // ウィンドウの破棄メッセージ
		PostQuitMessage(0); // WM_QUITメッセージの送信
		break;

	case WM_INPUT: // マウスの移動量・パッドの状態（Raw Input。それぞれ自分の分だけ読む）
		MouseOnRawInput(lParam);
		PadOnRawInput(lParam);
		return DefWindowProc(hWnd, uMsg, wParam, lParam);

	case WM_INPUT_DEVICE_CHANGE: // パッドをつないだ・外した
		PadOnDeviceChange(wParam, lParam);
		break;

	case WM_ACTIVATE: // ウィンドウが選ばれた／選ばれなくなった
		// 選ばれなくなったら、その場でカーソルを返す（選ばれたときに取るかは、毎フレーム UpdateMouseLock が決める）
		if (LOWORD(wParam) == WA_INACTIVE) {
			KeyboardReset();
			MouseSetLock(false);
		}
		return DefWindowProc(hWnd, uMsg, wParam, lParam);

	case WM_KEYDOWN:
		if (wParam == VK_F11) {
			// 人の入力を止めているときは、全画面にしない（別の作業で押したキーで画面を覆わない）
			if ((lParam & (1LL << 30)) == 0 && !g_NoInput) SetFullscreen(hWnd, !g_Fullscreen);
			break;
		}
		KeyboardOnKeyDown((int)wParam, (lParam & (1LL << 30)) != 0);
		if (wParam == VK_ESCAPE && !g_Game.IsDemo())
		{
			SendMessage(hWnd, WM_CLOSE, 0, 0);
		}
		break;

	case WM_SYSKEYDOWN:
		if (wParam == VK_RETURN && (lParam & (1LL << 29)) != 0) {
			g_FullscreenEnterDown = true;
			if ((lParam & (1LL << 30)) == 0 && !g_NoInput) SetFullscreen(hWnd, !g_Fullscreen);
			return 0;
		}
		return DefWindowProc(hWnd, uMsg, wParam, lParam);

	case WM_SETCURSOR:
		// 全画面ではカーソルを隠す（メニューはマウスを使わない）。Tab で出したときだけ見せる
		if (g_Fullscreen && !g_MouseFree && LOWORD(lParam) == HTCLIENT) {
			SetCursor(nullptr);
			return TRUE;
		}
		return DefWindowProc(hWnd, uMsg, wParam, lParam);

	case WM_CLOSE:
	{
		if (g_AiTest) {
			// AI テストでは確認を出さずに終わる（メッセージボックスは前に出てしまう）
			ErrorBoxLog("終わり：ウィンドウを閉じた（" + std::to_string(g_AiTestFrame) + " フレーム）");
			DestroyWindow(hWnd);
			break;
		}
		MouseSetLock(false);	// 確認のメッセージボックスを押せるよう、カーソルを返す（キャンセルすれば次のフレームでまた取る）
		int ret = MessageBox(hWnd, "終了しますか？", "ゲーム", MB_OKCANCEL);
		if (ret == IDOK)
		{
			DestroyWindow(hWnd);
		}
		break;
	}

	default:
		// 通常のメッセージ処理はこの関数に任せる
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
	}
	return 0;
}


bool Initialize(HWND hWnd, const NET_OPTIONS& options)
{
	//COM初期化
	CoInitializeEx(nullptr, COINITBASE_MULTITHREADED);

	//DirectX初期化
	if (!DirectXInitialize(hWnd)) {
		return false;
	}

	//シェーダー初期化
	if (!Shader_Initialize(DirectXGetDevice(), DirectXGetDeviceContext())) {
		return false;
	}

	//ゲームの時間の初期化
	GameTimeInitialize();

	//マウス初期化
	MouseInitialize(hWnd);

	//パッド（PS4 コントローラー）初期化
	PadInitialize(hWnd);

	//音（XAudio2）の初期化と効果音の読み込み（音の機器がなくても、音なしで続ける）
	SoundInitialize();
	SeInitialize();

	//行動（入力を「ジャンプ」「つかむ」などに変える仕組み）初期化
	ActionInitialize();

	//形（箱・球・カプセル）の描画の部品の初期化
	ShapeInitialize();
	ModelInitialize();

	//画面表示の描画部品まで初期化してから、ゲームを初期化する
	Number2DInitialize();
	if (!g_Game.Initialize(options)) {
		ErrorBoxShow(hWnd, g_Game.GetNetSession().GetError().c_str(), TITLE);
		return false;
	}
#ifdef _DEBUG
	if (!g_ArmFilmSetup.empty()) {
		std::string error;
		if (!g_Game.StartArmFilm(g_ArmFilmSetup, error)) {
			ErrorBoxShow(hWnd, ("--arm-film の設定を確認してください：" + error).c_str(), TITLE);
			return false;
		}
	}
#endif

	return true;
}


void Finalize(void)
{
	//初期化と逆の順番で終了処理をする
	DebugWindowFinalize();
	g_Game.Finalize();
	Number2DFinalize();

	ModelFinalize();
	ShapeFinalize();

	SoundFinalize();
	PadFinalize();
	MouseFinalize();

	//シェーダー終了処理
	Shader_Finalize();

	//DirectX終了処理
	DirectXFinalize();

	//COM終了処理（CoInitializeEx と対）
	CoUninitialize();

	//タイマーの分解能を元に戻す（timeBeginPeriod と対）
	timeEndPeriod(1);
}

void Update(void)
{
	//ゲームの時間を1フレーム分進める（このフレームの計算はすべて同じ dt を使う）
	GameTimeUpdate();

	//入力は時間の次に更新する
	// 同じスレッドのデバッグ用ウィンドウを選んだときも、ゲームへキーを渡さない。
	if (g_AiTest) {
		// AI テスト：手順のファイルの操作を、人の入力と同じ場所（キーボード・マウスの部品）へ渡す（ウィンドウが選ばれていなくても使う）
		const AI_TEST_FRAME frame = g_AiTestCalc.Step();
		++g_AiTestFrame;
		KeyboardUpdateInjected(frame.Held);
		MouseInject(frame.MouseX, frame.MouseY);	// MouseUpdate の前（このフレームの移動量になる）
		g_AiTestShots = frame.Shots;
		g_AiTestQuit = frame.Quit;
	}
	else {
		if ((GetKeyState(VK_RETURN) & 0x8000) == 0) g_FullscreenEnterDown = false;
		if (GetActiveWindow() == g_MainWindow && !g_FullscreenEnterDown) KeyboardUpdate();
		else KeyboardReset();
	}

	//試合中はカーソルを取り、マウスで視界を回す（Tab で出す・戻す）。ロックの切り替えは MouseUpdate の前
	UpdateMouseLock();
	MouseUpdate();
	PadUpdate();

	//キーボード・マウスの状態を「行動」に変える（ロックの切り替えのあとなので、切り替えた瞬間はマウスの移動量が 0）
	ActionUpdate();

	//SHARE / V で振動のオン・オフを切り替える（オンにしたら短く振動して知らせる。タイトルバーにも出す）
	bool toggleRumble = false;
	for (int device = 0; device < ACTION_DEVICE_COUNT; ++device) {
		if (g_Game.GetNetSession().IsOnline() && device != g_Game.GetNetSession().GetLocalDevice()
			&& device != ACTION_DEVICE_KEYBOARD) continue;
		if (ActionIsTrigger(device, ACTION_RUMBLE_TOGGLE)) toggleRumble = true;
	}
	if (toggleRumble) {
		PadSetRumbleEnabled(!PadIsRumbleEnabled());
		if (PadIsRumbleEnabled()) {
			for (int pad = 0; pad < PAD_COUNT; ++pad) {
				if (g_Game.GetNetSession().IsOnline() && pad != g_Game.GetNetSession().GetLocalDevice()) continue;
				PadRumble(pad, RUMBLE_ON_NOTICE_STRENGTH, RUMBLE_ON_NOTICE_STRENGTH, RUMBLE_ON_NOTICE_SECONDS);
			}
		}
	}

	g_Game.Update();

	//鳴り終わった音の後片づけ
	SoundUpdate();
}

void Draw(void)
{
	Shader_Begin();

	Clear();

	g_Game.Draw();
}

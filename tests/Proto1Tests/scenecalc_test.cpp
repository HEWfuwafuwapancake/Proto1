// タイトル・試合・結果の遷移とメニューの主な動き（DirectX なし）
#include <gtest/gtest.h>
#include "physics/scenecalc.h"
#include "physics/podiumcalc.h"

namespace Proto1Tests
{
	// キャラ選択はミオ、ガンテツ、ノヴァの3体を左右に循環する。
	TEST(SceneCalcTest, CycleCharacter_ThreeFightersInBothDirections)
	{
		EXPECT_EQ(CHARACTER_MEKAGIRL, CHARACTER_DEFAULT);
		EXPECT_EQ(CHARACTER_GOTSUROBO, SceneCalc::CycleCharacter(CHARACTER_DEFAULT, 1));
		EXPECT_EQ(CHARACTER_RG123, SceneCalc::CycleCharacter(CHARACTER_GOTSUROBO, 1));
		EXPECT_EQ(CHARACTER_DEFAULT, SceneCalc::CycleCharacter(CHARACTER_RG123, 1));
		EXPECT_EQ(CHARACTER_RG123, SceneCalc::CycleCharacter(CHARACTER_DEFAULT, -1));
	}

	TEST(SceneCalcTest, Options_HoldRepeatsAfterDelayAndStopsAtEnds)
	{
		SceneCalc scene;
		scene.Start(false);
		scene.Step({ true, false, -1 }, false);
		ASSERT_EQ(SCENE_OPTIONS, scene.GetScene());
		const auto hold = [&](float y, int frames) {
			for (int i = 0; i < frames; ++i) scene.Step({ false, false, y }, false);
		};
		hold(-1, 40); // 前画面で倒していた分は持ち越さない
		EXPECT_EQ(0, scene.GetCursor());
		hold(0, 1);
		hold(-1, 1);
		EXPECT_EQ(1, scene.GetCursor());
		hold(-1, 20);
		EXPECT_EQ(1, scene.GetCursor());
		hold(-1, 1);
		EXPECT_EQ(2, scene.GetCursor());
		hold(-1, 5);
		EXPECT_EQ(2, scene.GetCursor());
		hold(-1, 1);
		EXPECT_EQ(3, scene.GetCursor());
		hold(-0.45f, 30);
		hold(0, 30);
		EXPECT_EQ(3, scene.GetCursor());
		hold(1, 1);
		EXPECT_EQ(2, scene.GetCursor());
		hold(1, 60);
		EXPECT_EQ(0, scene.GetCursor());
		hold(0, 1);
		hold(-1, 30 + OPTION_ITEM_COUNT * 6);
		EXPECT_EQ(OPTION_ITEM_BACK, scene.GetCursor());
	}

	TEST(SceneCalcTest, Map_HoldCyclesAndReleaseRearms)
	{
		SceneCalc scene;
		scene.Start(true);
		scene.Step({ true, false, 0 }, false);
		SCENE_INPUT input{};
		input.MoveX = 0.9f;
		for (int i = 0; i < 22; ++i) scene.Step(input, false);
		EXPECT_EQ(STAGE_MAP_NEON, scene.GetMap());
		scene.Step({}, false);
		input.MoveX = -0.9f;
		scene.Step(input, false);
		EXPECT_EQ(STAGE_MAP_MARKET, scene.GetMap());
	}

	static void SelectMode(SceneCalc& scene, MODE_ITEM item)
	{
		while (scene.GetCursor() != item) {
			const float direction = scene.GetCursor() < item ? -1.0f : 1.0f;
			scene.Step({ false, false, 0.0f }, false);
			scene.Step({ false, false, direction }, false);
		}
	}

	// キャラ選択の決定でマップ選択へ進み、マップ選択の決定で試合を始める。
	static void StartMatch(SceneCalc& scene)
	{
		scene.Step({ true, false, 0 }, false);
		scene.Step({ true, false, 0 }, false);
	}

	// 練習だけ60秒の終了からモード選択へ戻り、元の対戦ルールを保つ。
	TEST(SceneCalcTest, TutorialReturnsToModesAndKeepsRule)
	{
		SceneCalc scene;
		scene.Start(false);
		scene.CycleRule(1);
		scene.ShowModes();
		SelectMode(scene, MODE_ITEM_TUTORIAL);
		EXPECT_EQ(SCENE_EVENT_START_TUTORIAL, scene.Step({ true, false, 0.0f }, false));
		EXPECT_TRUE(scene.IsTutorial());
		EXPECT_EQ(SCENE_MATCH, scene.GetScene());
		EXPECT_EQ(STAGE_MAP_POST_OFFICE, scene.GetMap());
		EXPECT_EQ(GAME_RULE_GAME, scene.GetRule());
		EXPECT_EQ(SCENE_EVENT_BACK_MENU, scene.Step({}, true));
		EXPECT_FALSE(scene.IsTutorial());
		EXPECT_EQ(SCENE_MODE_SELECT, scene.GetScene());
		EXPECT_EQ(GAME_RULE_DEBUG, scene.GetRule());
	}

	// 操作練習のポーズから再開しても開始状態を保ち、途中終了で対戦方法へ戻れる。
	TEST(SceneCalcTest, TutorialPauseResumeAndExit)
	{
		SceneCalc scene;
		scene.Start(false);
		scene.ShowModes();
		SelectMode(scene, MODE_ITEM_TUTORIAL);
		scene.Step({ true, false, 0.0f }, false);
		SCENE_INPUT pause{};
		pause.Pause = true;
		scene.Step(pause, false);
		EXPECT_EQ(SCENE_PAUSE, scene.GetScene());
		scene.Step(pause, false);
		EXPECT_EQ(SCENE_MATCH, scene.GetScene());
		scene.Step(pause, false);
		scene.Step({}, false);
		scene.Step({ false, false, -1.0f }, false);
		EXPECT_EQ(SCENE_EVENT_BACK_MENU, scene.Step({ true, false, 0.0f }, false));
		EXPECT_FALSE(scene.IsTutorial());
		EXPECT_EQ(SCENE_MODE_SELECT, scene.GetScene());
	}

	// メニューを上へ戻る移り方だけを「戻る」とし、先へ進む移り方は戻るにしない（戻るの音を結果で選ぶ。No.195）
	TEST(SceneCalcTest, BackTransition_OnlyWhenReturningUpTheMenu)
	{
		EXPECT_TRUE(SceneCalc::IsBackTransition(SCENE_OPTIONS, SCENE_MODE_SELECT));
		EXPECT_TRUE(SceneCalc::IsBackTransition(SCENE_MODE_SELECT, SCENE_GAME_START));
		EXPECT_TRUE(SceneCalc::IsBackTransition(SCENE_MAP_SELECT, SCENE_TITLE));
		EXPECT_FALSE(SceneCalc::IsBackTransition(SCENE_MODE_SELECT, SCENE_OPTIONS));
		EXPECT_FALSE(SceneCalc::IsBackTransition(SCENE_TITLE, SCENE_MAP_SELECT));
	}

	TEST(SceneCalcTest, Title_DecideOpensMapSelectThenStartsMatch)
	{
		SceneCalc scene;
		scene.Start(true);
		EXPECT_EQ((int)SCENE_TITLE, (int)scene.GetScene());
		EXPECT_EQ(GAME_RULE_DEBUG, scene.GetRule());
		EXPECT_EQ((int)SCENE_EVENT_NONE, (int)scene.Step({ false, false, 0 }, false));
		EXPECT_EQ((int)SCENE_EVENT_OPEN_MAP_SELECT, (int)scene.Step({ true, false, 0 }, false));
		EXPECT_EQ((int)SCENE_MAP_SELECT, (int)scene.GetScene());
		EXPECT_EQ((int)SCENE_EVENT_START_MATCH, (int)scene.Step({ true, false, 0 }, false));
		EXPECT_EQ((int)SCENE_MATCH, (int)scene.GetScene());
	}

	// マップ選択は左右の弾きで1つずつ動き（一周する）、選んだマップで試合をして、もう一度でも同じマップを使う。
	// 戻るとキャラ選択へ戻る。
	TEST(SceneCalcTest, MapSelect_FlickCyclesMapKeptOnRetryAndBackReturnsToLobby)
	{
		SceneCalc scene;
		scene.Start(true);
		scene.Step({ true, false, 0 }, false);
		ASSERT_EQ((int)SCENE_MAP_SELECT, (int)scene.GetScene());
		EXPECT_EQ(STAGE_MAP_POST_OFFICE, scene.GetMap());
		SCENE_INPUT right{ false, false, 0 };
		right.MoveX = 1.0f;
		SCENE_INPUT left{ false, false, 0 };
		left.MoveX = -1.0f;
		scene.Step(right, false);
		scene.Step(right, false); // 連続移動の待ち時間内は次へ動かない
		EXPECT_EQ(STAGE_MAP_MARKET, scene.GetMap());
		scene.Step({ false, false, 0 }, false);
		scene.Step(left, false);
		scene.Step({ false, false, 0 }, false);
		scene.Step(left, false);
		EXPECT_EQ(STAGE_MAP_COLISEUM, scene.GetMap());
		EXPECT_EQ((int)SCENE_EVENT_BACK_LOBBY, (int)scene.Step({ false, false, 0, true }, false));
		EXPECT_EQ((int)SCENE_TITLE, (int)scene.GetScene());
		scene.Step({ true, false, 0 }, false);
		scene.Step({ false, false, 0 }, false);
		scene.Step(right, false);
		ASSERT_EQ(STAGE_MAP_POST_OFFICE, scene.GetMap());
		EXPECT_EQ((int)SCENE_EVENT_START_MATCH, (int)scene.Step({ true, false, 0 }, false));
		scene.Step({ true, false, 0 }, true);
		scene.Step({ true, false, 0 }, true); // 表彰をスキップ
		EXPECT_EQ((int)SCENE_EVENT_START_MATCH, (int)scene.Step({ true, false, 0 }, true));
		EXPECT_EQ(STAGE_MAP_POST_OFFICE, scene.GetMap());
	}

	TEST(SceneCalcTest, PodiumEndsAutomaticallyAndSkipDoesNotRetry)
	{
		SceneCalc scene;
		scene.Start(true);
		StartMatch(scene);
		scene.Step({}, true);
		for (int i = 0; i < PodiumCalc::FRAMES; ++i) {
			EXPECT_TRUE(scene.IsPodium());
			scene.Step({}, true);
		}
		EXPECT_FALSE(scene.IsPodium());
		EXPECT_EQ(SCENE_EVENT_START_MATCH, scene.Step({ true }, true));
		scene.Step({}, true);
		EXPECT_TRUE(scene.IsPodium());
		EXPECT_EQ(SCENE_EVENT_NONE, scene.Step({ true }, true));
		EXPECT_FALSE(scene.IsPodium());
		EXPECT_EQ(SCENE_RESULT, scene.GetScene());
	}

	// 時間切れはボタンを待たずに結果へ進む。
	TEST(SceneCalcTest, Match_TimeUpShowsResultWithoutDecide)
	{
		SceneCalc scene;
		scene.Start(true);
		StartMatch(scene);
		EXPECT_EQ((int)SCENE_EVENT_NONE, (int)scene.Step({ true, false, 0 }, false));
		EXPECT_EQ((int)SCENE_MATCH, (int)scene.GetScene());
		EXPECT_EQ((int)SCENE_EVENT_SHOW_RESULT, (int)scene.Step({ false, false, 0 }, true));
		EXPECT_EQ((int)SCENE_RESULT, (int)scene.GetScene());
		EXPECT_EQ((int)RESULT_ITEM_RETRY, scene.GetCursor());
	}

	TEST(SceneCalcTest, Restart_StartsMatchDuringPlayAfterTimeUpAndFromResult)
	{
		SceneCalc scene;
		scene.Start(true);
		StartMatch(scene);
		EXPECT_EQ((int)SCENE_EVENT_START_MATCH, (int)scene.Step({ false, true, 0 }, false));
		EXPECT_EQ((int)SCENE_EVENT_START_MATCH, (int)scene.Step({ true, true, 0 }, true));
		EXPECT_EQ((int)SCENE_MATCH, (int)scene.GetScene());
		scene.Step({ true, false, 0 }, true);
		scene.Step({ true, false, 0 }, true); // 表彰をスキップ
		scene.Step({ false, false, -1 }, true); // キャラ選択へを選んでいてもやり直せる
		EXPECT_EQ((int)SCENE_EVENT_START_MATCH, (int)scene.Step({ false, true, 0 }, true));
		EXPECT_EQ((int)SCENE_MATCH, (int)scene.GetScene());
	}

	// 結果の2つ目はキャラ選択へ戻り、3つ目はタイトル（オンラインはロビー）へ戻る。
	TEST(SceneCalcTest, Result_DecideRetriesBacksToCharacterSelectOrTitle)
	{
		SceneCalc scene;
		scene.Start(true);
		StartMatch(scene);
		scene.Step({ true, false, 0 }, true);
		scene.Step({ true, false, 0 }, true); // 表彰をスキップ
		EXPECT_EQ((int)SCENE_EVENT_START_MATCH, (int)scene.Step({ true, false, 0 }, true));
		EXPECT_EQ((int)SCENE_MATCH, (int)scene.GetScene());
		scene.Step({ true, false, 0 }, true);
		scene.Step({ true, false, 0 }, true); // 表彰をスキップ
		scene.Step({ false, false, -1 }, true);
		EXPECT_EQ((int)RESULT_ITEM_CHARACTER, scene.GetCursor());
		EXPECT_EQ((int)SCENE_EVENT_BACK_LOBBY, (int)scene.Step({ true, false, 0 }, true));
		EXPECT_EQ((int)SCENE_TITLE, (int)scene.GetScene());
		StartMatch(scene);
		scene.Step({ true, false, 0 }, true);
		scene.Step({ true, false, 0 }, true); // 表彰をスキップ
		for (int i = 0; i < 2; ++i) {
			scene.Step({ false, false, 0 }, true);
			scene.Step({ false, false, -1 }, true);
		}
		EXPECT_EQ((int)RESULT_ITEM_TITLE, scene.GetCursor());
		EXPECT_EQ((int)SCENE_EVENT_BACK_TITLE, (int)scene.Step({ true, false, 0 }, true));
		EXPECT_EQ((int)SCENE_TITLE, (int)scene.GetScene());
	}

	TEST(SceneCalcTest, Menu_EnteringWithHeldStickWaitsForNeutral)
	{
		SceneCalc scene;
		scene.Start(true);
		StartMatch(scene);
		scene.Step({ true, false, -1 }, true); // 入る前から倒している
		scene.Step({ true, false, -1 }, true); // 表彰をスキップ
		scene.Step({ false, false, -1 }, true);
		EXPECT_EQ((int)RESULT_ITEM_RETRY, scene.GetCursor());
		scene.Step({ false, false, 0 }, true);
		scene.Step({ false, false, -0.7f }, true);
		EXPECT_EQ((int)RESULT_ITEM_CHARACTER, scene.GetCursor());
		for (int i = 0; i < 3; ++i) scene.Step({ false, false, -1 }, true);
		scene.Step({ false, false, 1 }, true); // 戻さず逆に倒しても次の弾きにしない
		EXPECT_EQ((int)RESULT_ITEM_CHARACTER, scene.GetCursor());
		scene.Step({ false, false, 0.2f }, true);
		scene.Step({ false, false, 0.7f }, true);
		EXPECT_EQ((int)RESULT_ITEM_RETRY, scene.GetCursor());
	}

	// GAME START → 対戦方法（SOLO）→ キャラ選択 → 試合。結果からタイトルへ戻ると GAME START。
	TEST(SceneCalcTest, GameStart_ModeThenCharacterSelectAndResultReturnsToGameStart)
	{
		SceneCalc scene;
		scene.Start();
		EXPECT_EQ((int)SCENE_GAME_START, (int)scene.GetScene());
		scene.Step({ true, false, 0 }, false);
		EXPECT_EQ(SCENE_MODE_SELECT, scene.GetScene());
		scene.Step({ true, false, 0 }, false);
		EXPECT_EQ(SCENE_TITLE, scene.GetScene());
		EXPECT_TRUE(scene.IsSolo());
		EXPECT_EQ(SCENE_EVENT_OPEN_MAP_SELECT, scene.Step({ true, false, 0 }, false));
		EXPECT_EQ(SCENE_EVENT_START_MATCH, scene.Step({ true, false, 0 }, false));
		scene.Step({ true, false, 0 }, true);
		scene.Step({ true, false, 0 }, true); // 表彰をスキップ
		for (int i = 0; i < 2; ++i) {
			scene.Step({ false, false, 0 }, true);
			scene.Step({ false, false, -1 }, true);
		}
		EXPECT_EQ((int)SCENE_EVENT_BACK_TITLE, (int)scene.Step({ true, false, 0 }, true));
		EXPECT_EQ(SCENE_GAME_START, scene.GetScene());
	}

	// キャラ選択で切り替えたルールを、試合と RETRY で使う。
	TEST(SceneCalcTest, Rule_CycledInCharacterSelectIsKeptOnRetry)
	{
		SceneCalc scene;
		scene.ShowModes();
		scene.Step({ true, false, 0 }, false);
		ASSERT_EQ(SCENE_TITLE, scene.GetScene());
		EXPECT_EQ(GAME_RULE_GAME, scene.GetRule());
		scene.CycleRule(1);
		EXPECT_EQ(GAME_RULE_DEBUG, scene.GetRule());
		ASSERT_EQ(SCENE_EVENT_OPEN_MAP_SELECT, scene.Step({ true, false, 0 }, false));
		ASSERT_EQ(SCENE_EVENT_START_MATCH, scene.Step({ true, false, 0 }, false));
		ASSERT_EQ(SCENE_EVENT_SHOW_RESULT, scene.Step({ true, false, 0 }, true));
		scene.Step({ true, false, 0 }, true); // 表彰をスキップ
		EXPECT_EQ(SCENE_EVENT_START_MATCH, scene.Step({ true, false, 0 }, true));
		EXPECT_EQ(GAME_RULE_DEBUG, scene.GetRule());
	}

	// SOLO はすぐキャラ選択へ。キャラ選択から戻ると対戦方法の同じ行、さらに戻ると GAME START。
	TEST(SceneCalcTest, Modes_SoloLobbyBackToModesAndGameStart)
	{
		SceneCalc scene;
		scene.ShowModes();
		SelectMode(scene, MODE_ITEM_SOLO);
		scene.Step({ true, false, 0 }, false);
		EXPECT_EQ((int)SCENE_TITLE, (int)scene.GetScene());
		EXPECT_TRUE(scene.IsSolo());
		EXPECT_EQ((int)SCENE_EVENT_BACK_MENU, (int)scene.Step({ false, false, 0, true }, false));
		EXPECT_EQ((int)SCENE_MODE_SELECT, (int)scene.GetScene());
		EXPECT_EQ(MODE_ITEM_SOLO, scene.GetCursor());
		scene.Step({ false, false, 0, true }, false);
		EXPECT_EQ((int)SCENE_GAME_START, (int)scene.GetScene());
	}

	// オプションから元のメニューへ戻り、値変更・保存・標準への復帰をゲーム側に伝える。
	TEST(SceneCalcTest, Options_HomeChangesResetsAndReturnsWithoutStartingMatch)
	{
		SceneCalc scene;
		scene.Start();
		scene.Step({ false, false, -1 }, false);
		scene.Step({ true, false, 0 }, false);
		ASSERT_EQ(SCENE_OPTIONS, scene.GetScene());
		EXPECT_EQ(SCENE_EVENT_TUNING_CHANGE, scene.Step({ false, false, 0, false, false, 1 }, false));
		for (int i = 0; i < OPTION_ITEM_SAVE; ++i) {
			scene.Step({ false, false, 0 }, false);
			scene.Step({ false, false, -1 }, false);
		}
		EXPECT_EQ(SCENE_EVENT_OPTIONS_SAVE, scene.Step({ true, false, 0 }, false));
		EXPECT_EQ(SCENE_OPTIONS, scene.GetScene());
		scene.Step({ false, false, 0 }, false);
		scene.Step({ false, false, -1 }, false);
		EXPECT_EQ(SCENE_EVENT_TUNING_RESET, scene.Step({ true, false, 0 }, false));
		scene.Step({ false, false, -1 }, false);
		EXPECT_EQ(SCENE_EVENT_NONE, scene.Step({ true, false, 0 }, false));
		EXPECT_EQ(SCENE_GAME_START, scene.GetScene());
		EXPECT_EQ(1, scene.GetCursor());
	}

	// オプションの視点感度の行で左右を押すと、感度の変更をゲーム側に伝える。
	TEST(SceneCalcTest, Options_LookSensitivityChange)
	{
		SceneCalc scene;
		scene.Start();
		scene.Step({ false, false, -1 }, false);
		scene.Step({ true, false, 0 }, false);
		for (int i = 0; i < OPTION_ITEM_LOOK_SENSITIVITY; ++i) {
			scene.Step({ false, false, 0 }, false);
			scene.Step({ false, false, -1 }, false);
		}
		ASSERT_EQ(OPTION_ITEM_LOOK_SENSITIVITY, scene.GetCursor());
		EXPECT_EQ(SCENE_EVENT_LOOK_SENSITIVITY_CHANGE, scene.Step({ false, false, 0, false, false, 1 }, false));
		EXPECT_EQ(SCENE_EVENT_LOOK_SENSITIVITY_CHANGE, scene.Step({ false, false, 0, false, false, -1 }, false));
	}

	// オプションの操作の表示の行で左右を押すと、表示の変更をゲーム側に伝える。
	TEST(SceneCalcTest, Options_ControlGuideChange)
	{
		SceneCalc scene;
		scene.Start();
		scene.Step({ false, false, -1 }, false);
		scene.Step({ true, false, 0 }, false);
		for (int i = 0; i < OPTION_ITEM_CONTROL_GUIDE; ++i) {
			scene.Step({ false, false, 0 }, false);
			scene.Step({ false, false, -1 }, false);
		}
		ASSERT_EQ(OPTION_ITEM_CONTROL_GUIDE, scene.GetCursor());
		EXPECT_EQ(SCENE_EVENT_CONTROL_GUIDE_CHANGE, scene.Step({ false, false, 0, false, false, 1 }, false));
	}

	// オプションの「光と揺れをおさえる」の行で決定か左右を押すと、切り替えをゲーム側に伝える。
	TEST(SceneCalcTest, Options_CalmChange)
	{
		SceneCalc scene;
		scene.Start();
		scene.Step({ false, false, -1 }, false);
		scene.Step({ true, false, 0 }, false);
		for (int i = 0; i < OPTION_ITEM_CALM; ++i) {
			scene.Step({ false, false, 0 }, false);
			scene.Step({ false, false, -1 }, false);
		}
		ASSERT_EQ(OPTION_ITEM_CALM, scene.GetCursor());
		EXPECT_EQ(SCENE_EVENT_CALM_CHANGE, scene.Step({ false, false, 0, false, false, 1 }, false));
		scene.Step({ false, false, 0 }, false);
		EXPECT_EQ(SCENE_EVENT_CALM_CHANGE, scene.Step({ true, false, 0 }, false));
	}

	// オプションから耐久の減る量の表を開き、値の変更を伝えて、戻るとオプションの同じ行へ戻る。
	TEST(SceneCalcTest, Options_ArmCostsChangeAndReturnToOptions)
	{
		SceneCalc scene;
		scene.Start();
		scene.Step({ false, false, -1 }, false);
		scene.Step({ true, false, 0 }, false);
		for (int i = 0; i < OPTION_ITEM_ARM_COSTS; ++i) {
			scene.Step({ false, false, 0 }, false);
			scene.Step({ false, false, -1 }, false);
		}
		scene.Step({ true, false, 0 }, false);
		ASSERT_EQ(SCENE_ARM_COSTS, scene.GetScene());
		EXPECT_EQ(SCENE_EVENT_ARM_COST_CHANGE, scene.Step({ false, false, 0, false, false, -1 }, false));
		EXPECT_EQ(SCENE_EVENT_NONE, scene.Step({ false, false, 0, true }, false));
		EXPECT_EQ(SCENE_OPTIONS, scene.GetScene());
		EXPECT_EQ(OPTION_ITEM_ARM_COSTS, scene.GetCursor());
	}

	// オプションからサウンドの画面を開き、音量の行の左右で変更を伝え、戻るの行では伝えず、戻るとオプションの同じ行へ戻る。
	TEST(SceneCalcTest, Options_SoundVolumeChangeAndReturnToOptions)
	{
		SceneCalc scene;
		scene.Start();
		scene.Step({ false, false, -1 }, false);
		scene.Step({ true, false, 0 }, false);
		for (int i = 0; i < OPTION_ITEM_SOUND; ++i) {
			scene.Step({ false, false, 0 }, false);
			scene.Step({ false, false, -1 }, false);
		}
		scene.Step({ true, false, 0 }, false);
		ASSERT_EQ(SCENE_SOUND, scene.GetScene());
		EXPECT_EQ(SOUND_ITEM_MASTER, scene.GetCursor());
		EXPECT_EQ(SCENE_EVENT_SOUND_VOLUME_CHANGE, scene.Step({ false, false, 0, false, false, -1 }, false));
		for (int i = 0; i < SOUND_ITEM_BACK; ++i) {
			scene.Step({ false, false, 0 }, false);
			scene.Step({ false, false, -1 }, false);
		}
		ASSERT_EQ(SOUND_ITEM_BACK, scene.GetCursor());
		EXPECT_EQ(SCENE_EVENT_NONE, scene.Step({ false, false, 0, false, false, 1 }, false));
		scene.Step({ true, false, 0 }, false);
		EXPECT_EQ(SCENE_OPTIONS, scene.GetScene());
		EXPECT_EQ(OPTION_ITEM_SOUND, scene.GetCursor());
		EXPECT_TRUE(SceneCalc::IsBackTransition(SCENE_SOUND, SCENE_OPTIONS));
	}

	// 表の行が見せる数より多いとき、選んでいる行が下の端・上の端を越えたぶんだけスクロールし、見えている間は動かさない。
	TEST(SceneCalcTest, ScrollTopFollowsSelectedRowOnlyWhenItLeavesView)
	{
		EXPECT_EQ(0, SceneCalcScrollTop(0, 7, 8, 10));
		EXPECT_EQ(1, SceneCalcScrollTop(0, 8, 8, 10));
		EXPECT_EQ(2, SceneCalcScrollTop(1, 9, 8, 10));
		EXPECT_EQ(2, SceneCalcScrollTop(2, 3, 8, 10));
		EXPECT_EQ(1, SceneCalcScrollTop(2, 1, 8, 10));
		EXPECT_EQ(1, SceneCalcScrollTop(1, -1, 8, 10));
		EXPECT_EQ(0, SceneCalcScrollTop(0, 7, 8, 8));
	}

	// モード選択からの設定変更でも、ルールと戻り先のカーソルを保つ。
	TEST(SceneCalcTest, Options_ModesKeepRuleAndReturnToOptionsRow)
	{
		SceneCalc scene;
		scene.Start();
		scene.Step({ true, false, 0 }, false);
		scene.Step({ true, false, 0 }, false);
		scene.CycleRule(1);
		ASSERT_EQ(GAME_RULE_DEBUG, scene.GetRule());
		scene.Step({ false, false, 0, true }, false);
		ASSERT_EQ(SCENE_MODE_SELECT, scene.GetScene());
		SelectMode(scene, MODE_ITEM_OPTIONS);
		scene.Step({ true, false, 0 }, false);
		ASSERT_EQ(SCENE_OPTIONS, scene.GetScene());
		scene.Step({ false, false, 0, true }, false);
		EXPECT_EQ(SCENE_MODE_SELECT, scene.GetScene());
		EXPECT_EQ(MODE_ITEM_OPTIONS, scene.GetCursor());
		EXPECT_EQ(GAME_RULE_DEBUG, scene.GetRule());
	}

	TEST(SceneCalcTest, Modes_HostAndValidatedJoinOpenLobby)
	{
		SceneCalc scene;
		scene.ShowModes();
		SelectMode(scene, MODE_ITEM_HOST);
		EXPECT_EQ((int)SCENE_EVENT_HOST, (int)scene.Step({ true, false, 0 }, false));
		scene.OpenLobby();
		EXPECT_EQ((int)SCENE_TITLE, (int)scene.GetScene());
		scene.Step({ false, false, 0, true }, false);
		SelectMode(scene, MODE_ITEM_JOIN);
		scene.Step({ true, false, 0 }, false);
		EXPECT_EQ((int)SCENE_JOIN_ADDRESS, (int)scene.GetScene());
		EXPECT_EQ((int)SCENE_EVENT_NONE, (int)scene.Step({ true, false, 0, false, false }, false));
		EXPECT_EQ((int)SCENE_EVENT_JOIN, (int)scene.Step({ true, false, 0, false, true }, false));
		scene.Step({ false, false, 0, true }, false);
		EXPECT_EQ((int)SCENE_MODE_SELECT, (int)scene.GetScene());
		scene.OpenLobby(); // 参加成功後も切断時には直接モード選択へ戻せる。
		scene.ShowModes();
		EXPECT_EQ((int)SCENE_MODE_SELECT, (int)scene.GetScene());
	}

	// 試合中のメニュー：開く・閉じる、2つ目でキャラ選択、3つ目でタイトルへ。時間切れのあとは開かない
	TEST(SceneCalcTest, Pause_ResumesOrBacksToLobbyOrTitle)
	{
		SceneCalc scene;
		scene.Start(false);
		scene.Step({ true, false, 0 }, false); // モード選択へ
		scene.Step({ true, false, 0 }, false); // キャラ選択へ
		StartMatch(scene); // マップ選択を通って試合へ
		ASSERT_EQ((int)SCENE_MATCH, (int)scene.GetScene());
		SCENE_INPUT pause{ false, false, 0 };
		pause.Pause = true;
		EXPECT_EQ((int)SCENE_EVENT_NONE, (int)scene.Step(pause, false));
		EXPECT_EQ((int)SCENE_PAUSE, (int)scene.GetScene());
		EXPECT_EQ((int)SCENE_EVENT_NONE, (int)scene.Step(pause, false));
		EXPECT_EQ((int)SCENE_MATCH, (int)scene.GetScene());

		scene.Step(pause, false);
		scene.Step({ false, false, -1.0f }, false);
		EXPECT_EQ((int)SCENE_EVENT_BACK_LOBBY, (int)scene.Step({ true, false, 0 }, false));
		EXPECT_EQ((int)SCENE_TITLE, (int)scene.GetScene());

		StartMatch(scene); // もう一度試合へ
		scene.Step(pause, false);
		scene.Step({ false, false, -1.0f }, false);
		scene.Step({ false, false, 0 }, false);
		scene.Step({ false, false, -1.0f }, false);
		EXPECT_EQ((int)SCENE_EVENT_BACK_TITLE, (int)scene.Step({ true, false, 0 }, false));
		EXPECT_EQ((int)SCENE_GAME_START, (int)scene.GetScene());

		SceneCalc finished;
		finished.Start(true);
		StartMatch(finished);
		finished.Step(pause, true); // 時間切れではメニューを開かず結果へ
		EXPECT_EQ((int)SCENE_RESULT, (int)finished.GetScene());
	}
}

// タイトルで30秒連続で放置したときだけ開始。操作や試合終了で戻り、次は別のマップ。
TEST(SceneCalcTest, AttractDemo)
{
	SceneCalc scene;
	scene.Start();
	for (int i = 0; i < 1799; ++i) EXPECT_FALSE(scene.StepDemo(false, false));
	EXPECT_FALSE(scene.StepDemo(true, false));
	for (int i = 0; i < 1799; ++i) EXPECT_FALSE(scene.StepDemo(false, false));
	EXPECT_TRUE(scene.StepDemo(false, false));
	EXPECT_TRUE(scene.IsDemo());
	EXPECT_EQ(SCENE_MATCH, scene.GetScene());
	const auto map = scene.GetMap();
	EXPECT_TRUE(scene.StepDemo(true, false));
	EXPECT_EQ(SCENE_GAME_START, scene.GetScene());
	for (int i = 0; i < 1800; ++i) scene.StepDemo(false, false);
	EXPECT_TRUE(scene.IsDemo());
	EXPECT_NE(map, scene.GetMap());
	EXPECT_TRUE(scene.StepDemo(false, true));
	EXPECT_FALSE(scene.IsDemo());
	EXPECT_EQ(SCENE_GAME_START, scene.GetScene());
	scene.ShowModes();
	for (int i = 0; i < 1800; ++i) scene.StepDemo(false, false);
	EXPECT_EQ(SCENE_MODE_SELECT, scene.GetScene());
}

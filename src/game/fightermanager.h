#pragma once

#include "game/fighter.h"
#include "game/effect.h"
#include "game/toyeffect.h"
#include "game/hitboxview.h"
#include "physics/scenecalc.h"
#include "physics/spawncalc.h"
#include "physics/escapecalc.h"
#include "physics/tuningcalc.h"

/// @brief 1回の撃破（攻撃した人がいる場外）の記録（HUD の「KO!」とお知らせに使う。見た目だけ）
struct KO_RECORD
{
	int Killer = -1;		///< 場外にした人のスロット番号（0〜3）
	int Victim = -1;		///< 場外になった人のスロット番号（0〜3）
	bool Finish = false;	///< 決め手の当たりで吹っ飛んで場外になったか（true：決め手、false：ふつう）
};

/// @brief 覚えておく撃破の記録の数（これより古いものは上書きする）
static constexpr int KO_RECORD_KEEP = 8;

/// @brief 4体の寿命・体当たり・攻撃と保持・KOの記録を管理する
class FighterManager
{
public:
	/// @brief キャラごとの描画モデルを読み込む（起動時に1回）
	void LoadModels();
	/// @brief お手本の姿勢を別に再生するため、読み込み済みのモデルを取得する
	const SkinnedModel& GetModel(CHARACTER_TYPE character) const { return m_Models[character]; }
	/// @brief キャラごとの描画モデルを解放する
	void Finalize();
	/// @brief 参加した機器を各スロットに割り当て、空きはダミーとして初期化する
	/// @param stage 浮島と場外の線を読むステージ
	/// @param participants 参加者
	/// @param effects 当たりの火花などを出すエフェクトの管理（腕からも SpawnEffect で使う）
	/// @param toys 被弾・場外・腕破壊・撃墜の図形演出
	void Initialize(const Stage& stage, const VersusCalc& participants, EffectManager& effects, ToyEffectManager& toys);
	/// @brief 参加者・KO数・順位の計算結果を読み取る
	const VersusCalc& GetVersus() const { return m_Versus; }
	/// @brief 表彰用にカプセル取得を1回記録する
	void RecordPickup(int slot) { m_Versus.RecordPickup(slot); }
	/// @brief 人のスロットにカメラと腕をつなぐ（どちらのResetより前でもよい）
	void BindPlayer(int slot, const Camera& camera, const ArmManager& arms);
	/// @brief 試合のルール・復活先を選ぶ乱数の種・攻撃と配置の設定を渡す
	/// @param tutorial 復活先を設定する（true：練習の開始位置、false：通常の復活ルール）
	void SetMatchSettings(GAME_RULE rule, uint32_t seed, const MATCH_TUNING& tuning, bool tutorial);
	/// @brief 全員の体・攻撃記録・得点を戻す（割り当てはそのまま）
	void Reset();
	/// @brief 全員の体を更新し、場外の得点を記録してから体当たりを解く
	void Update();
	/// @brief カメラ更新後、人の向きを更新する
	void UpdateFacing();
	/// @brief 左右の腕の処理後、全員の描画専用のアニメを更新する
	void UpdateAnimation();
	/// @brief 全員の体を描く（targetは強調するスロット、なしは-1）
	void Draw(int target) const;
	/// @brief 体への参照を取得する（slotは0〜3）
	Fighter& GetFighter(int slot) { return m_Fighters[slot]; }
	/// @brief 読み取り専用の体への参照を取得する（slotは0〜3）
	const Fighter& GetFighter(int slot) const { return m_Fighters[slot]; }
	/// @brief 相手の体とつかめる状態を取得する（自分・無効・復活待ちは空の候補）
	/// @param index 相手のスロット番号（0〜3。全APIで同じ番号を使う）
	/// @param self 候補を読む自分のスロット番号（0〜3）
	TENTACLE_TARGET GetTarget(int index, int self) const;
	/// @brief 近接攻撃で当てられる相手の体を取得する（つかまれている相手にも当たる。自分・無効・復活待ちは空の候補）
	/// @param index 相手のスロット番号（0〜3）
	/// @param self 候補を読む自分のスロット番号（0〜3）
	TENTACLE_TARGET GetMeleeTarget(int index, int self) const;
	/// @brief 体が生存しているか取得する（無効な番号はfalse）
	bool IsActive(int index) const;
	/// @brief ダメージ%を取得する（無効な番号は0）
	float GetPercent(int index) const;
	/// @brief KO数を取得する（無効な番号は0）
	int GetScore(int slot) const { return m_Versus.GetScore(slot); }
	/// @brief KO数が1以上で、いちばん多いか取得する（同点はみな true。ダミー・無効な番号は false）
	bool IsScoreLeader(int slot) const { return m_Versus.GetScore(slot) >= 1 && m_Versus.GetRank(slot) == 1; }
	/// @brief 自分以外の生存中の体をつかむ（保持中ならfalse）。成功時に攻撃者も記録する
	bool Grab(int index, int attacker);
	/// @brief 指定したスロットが相手を保持しているか取得する
	bool IsHeldBy(int index, int holder) const;
	/// @brief つかまれている人の、抜けるまでの連打の進み具合を取得する（HUD のレバガチャのゲージに使う）
	/// @param index スロット番号（0〜3）
	/// @return 0（数え始め）〜1（抜ける）。つかまれていない・無効な番号は -1
	float GetEscapeProgress(int index) const;
	/// @brief つかんでいる相手のスロット番号を取得する（だれもつかんでいなければ -1）
	/// @param holder つかんでいる側のスロット番号（0〜3）
	int GetHeldTarget(int holder) const;
	/// @brief 自分が保持中の体の中心位置を設定する
	void MoveHeld(int index, int holder, const VEC3& center);
	/// @brief 自分の保持を解除する
	/// @param throwTarget 投げを設定する（true：ダメージを足して指定した3D方向へ投げる、false：その場で離す）
	void Release(int index, int holder, bool throwTarget, const VEC3& direction, float damage, float power);
	/// @brief 攻撃者を記録し、ダメージを足して固定角で吹っ飛ばす（自分・無効・復活待ちは無視）
	void Hit(int index, int attacker, const XMFLOAT3& direction, float damage, float power);
	/// @brief 自分のダメージ%を減らす（無効な番号・復活待ちは無視。リペア）
	void Heal(int index, float amount);
	/// @brief 攻撃者を記録し、ダメージ%だけを足す（速度はそのまま）
	/// @return 相手に効いたら true（ガードされた場合などは false）
	bool AddDamage(int index, int attacker, float damage);
	/// @brief 攻撃者を記録し、ダメージを足して指定した3D方向へ吹っ飛ばす（つかまれている相手はダメージだけ足し、つかまれたままにする）
	/// @return 相手に効いたら true（ガードされた場合などは false）
	/// @param maxHitstun 操作不能時間の上限（秒）
	/// @param extraVictimHitstop つかまれていない相手だけに足す停止フレーム数
	/// @param baseScale 0% でも飛ぶ速さにかける倍率（1 でふつう。小さいほど % 頼みになる）
	bool Launch(int index, int attacker, const VEC3& direction, float damage, float power,
		float maxHitstun = FLT_MAX, int extraVictimHitstop = 0, float baseScale = 1.0f);
	/// @brief 状態異常をかけて攻撃者を記録する（隠れるだけは自分にもかけられ、攻撃者を記録しない）
	/// @return かけられたら true
	bool ApplyStatus(int index, int attacker, STATUS_TYPE type, float seconds, float value);
	/// @brief 地面に残る攻撃（トゲの茨）の効き目を、刀のワープ中の無敵などを通さずにかける（毎フレーム呼ぶ）
	/// @param index 相手のスロット番号
	/// @param attacker 置いた人のスロット番号
	/// @param type かける状態異常
	/// @param seconds 状態異常の続く秒数
	/// @param value 状態異常の値（茨なら歩く速さの倍率）
	/// @param damage 足すダメージ%（0 以下なら足さない）
	/// @return かけられたら true（相手でない・復活待ちなら false）
	bool ApplyHazard(int index, int attacker, STATUS_TYPE type, float seconds, float value, float damage);
	/// @brief 相手が攻撃した人の側を防いでいる（刀のワープ中など）か取得する（攻撃が来た位置は攻撃した人の体の中心とみなす）
	bool IsGuarded(int index, int attacker) const;
	/// @brief ヒットストップを始める（無効な番号・復活待ちは無視）
	/// @param index スロット番号（0〜3）
	/// @param frames 止めるフレーム数
	/// @param shake 止まっている間、体を震わせるか（true：当てられた人、false：当てた人）
	void StartHitstop(int index, int frames, bool shake);
	/// @brief その人の画面の揺れ（画ぶれ）を足す（Game が TakeShake でカメラへ渡す。描画だけ）
	/// @param index スロット番号（0〜3。無効な番号は無視）
	/// @param strength 足す強さ（0〜1）
	void AddShake(int index, float strength);
	/// @brief 足された画面の揺れを取り出し、記録を消す
	/// @param index スロット番号（0〜3）
	/// @return 取り出した強さ（なし・無効な番号は 0）
	float TakeShake(int index);
	/// @brief その人の画面に重ねる白い光を足す（Game が TakeScreenFlash で HUD へ渡す。描画だけ）
	/// @param index スロット番号（0〜3。無効な番号は無視）
	/// @param flash 足す強さ（ふち・全体。それぞれ上限 1）
	void AddScreenFlash(int index, const SCREEN_FLASH& flash);
	/// @brief 足された画面の光を取り出し、記録を消す
	/// @param index スロット番号（0〜3）
	/// @return 取り出した強さ（なし・無効な番号は 0）
	SCREEN_FLASH TakeScreenFlash(int index);
	/// @brief 足元から、背の高さの割合だけ上の点を取得する（エフェクトを出す場所に使う）
	/// @param index スロット番号（0〜3）
	/// @param heightRate 背の高さに対する割合（0：足元、1：頭のてっぺん）
	VEC3 GetBodyPoint(int index, float heightRate) const;
	/// @brief エフェクトを出す（見た目だけ。EffectManager::Spawn と同じ）
	/// @param id 出し方の型
	/// @param position 出す位置
	/// @param direction 向き（火花の飛ぶ向きなど）
	/// @param tint 粒の色を変えるとき、その色（nullptr なら表の色）
	void SpawnEffect(EFFECT_ID id, const VEC3& position, const VEC3& direction, const PARTICLE_COLOR* tint = nullptr);
	/// @brief 体や腕に付いて動くエフェクトを出す（溜めの粒・砲口の光など。動いてもその人についていく）
	/// @param slot 付いていく人の番号
	/// @param id 出し方の型
	/// @param position 出す位置（描いている腕の先など、見た目の位置）
	/// @param direction 向き
	/// @param tint 粒の色を変えるとき、その色（nullptr なら表の色）
	void SpawnBodyEffect(int slot, EFFECT_ID id, const VEC3& position, const VEC3& direction, const PARTICLE_COLOR* tint = nullptr);
	/// @brief 壊れた腕の位置にその腕の色で□を出す
	void SpawnArmBreak(const VEC3& position, const PARTICLE_COLOR& color);
	/// @brief 仕掛けが発動した足元から白い＝を出す
	void SpawnGimmickToy(const VEC3& feet);
	/// @brief 本体色の六角形を出す。取得時は拾った人の番号、出現時は -1
	void SpawnCapsuleToy(const VEC3& center, const XMFLOAT4& color, int slot = -1);
	/// @brief 地面から上へ瞬間的に散る○を出す（見た目だけ。当たりはない）
	/// @param position 出す地面の位置
	/// @param color ○の色
	void SpawnToyDust(const VEC3& position, const PARTICLE_COLOR& color);
	/// @brief 地面の円周（半径 TOY_DUST_RING_RADIUS）から上へ瞬間的に散る○を出す（見た目だけ。当たりはない）
	/// @param center 円の中心の地面の位置
	/// @param color ○の色
	void SpawnToyDustRing(const VEC3& center, const PARTICLE_COLOR& color);
	/// @brief 全員の腕の更新後に、同じフレームの被弾を1人1回にまとめる
	void FlushDamageEffects();
	/// @brief 当たり判定を見せる部品をつなぐ（Game が持つ。腕からの ShowHit〇〇 をここへ渡す）
	/// @param view 当たり判定を見せる部品
	void BindHitboxView(HitboxView& view) { m_HitboxView = &view; }
	/// @brief 攻撃の当たりを調べた球を、当たり判定の表示へ渡す（見た目だけ。表示していなければ何もしない）
	/// @param sphere 球
	/// @param color 描く色の種類
	void ShowHitSphere(const SPHERE& sphere, HITBOX_COLOR color = HITBOX_COLOR_ATTACK) { if (m_HitboxView != nullptr) m_HitboxView->AddSphere(sphere, color); }
	/// @brief 攻撃の当たりを調べたカプセル（太さのある線・通り道）を、当たり判定の表示へ渡す（見た目だけ）
	/// @param capsule カプセル
	/// @param color 描く色の種類
	void ShowHitCapsule(const CAPSULE& capsule, HITBOX_COLOR color = HITBOX_COLOR_ATTACK) { if (m_HitboxView != nullptr) m_HitboxView->AddCapsule(capsule, color); }
	/// @brief 攻撃の当たりを調べた、線に沿って伸ばした箱を、当たり判定の表示へ渡す（見た目だけ。引数は HitboxView::AddBox と同じ）
	/// @param start 箱の一方の端の面の中心
	/// @param end 箱のもう一方の端の面の中心
	/// @param width 箱の幅（水平に近い向き）
	/// @param height 箱の厚さ
	/// @param color 描く色の種類
	void ShowHitBox(const VEC3& start, const VEC3& end, float width, float height, HITBOX_COLOR color)
	{
		if (m_HitboxView != nullptr) m_HitboxView->AddBox(start, end, width, height, color);
	}
	/// @brief 攻撃の当たりを調べた扇を、当たり判定の表示へ渡す（見た目だけ。引数は AreaCalcInSector と同じ）
	/// @param origin 扇の中心
	/// @param forward 扇の正面（上下に傾いていれば傾けて描く）
	/// @param minRadius 内側の半径
	/// @param radius 外側の半径
	/// @param halfAngle 左右それぞれの開き（ラジアン）
	/// @param halfHeight 上下それぞれの幅
	void ShowHitSector(const VEC3& origin, const VEC3& forward, float minRadius, float radius, float halfAngle, float halfHeight)
	{
		if (m_HitboxView != nullptr) m_HitboxView->AddSector(origin, forward, minRadius, radius, halfAngle, halfHeight);
	}
	/// @brief ほかの人からロックオンされない（隠れている）か取得する（無効な番号はfalse）
	bool IsHidden(int index) const;
	/// @brief 保持されていない体を指定速度で押し出し、攻撃者を記録する（%は変えない）
	void Push(int index, int attacker, const VEC3& velocity);
	/// @brief Reset からの撃破の数を取得する（HUD はこの数が増えたら、増えた分の記録を読む）
	int GetKoRecordCount() const { return m_KoRecordCount; }
	/// @brief 撃破の記録を取得する
	/// @param number Reset からの何番目か（0〜GetKoRecordCount()-1。新しい KO_RECORD_KEEP 件だけ正しい）
	const KO_RECORD& GetKoRecord(int number) const { return m_KoRecords[number % KO_RECORD_KEEP]; }

private:
	bool CanAttack(int index, int attacker);
	HitboxView* m_HitboxView = nullptr; // 当たり判定の表示（Game が持つ。見た目だけ）
	ToyEffectManager* m_Toys = nullptr; // Game が持つ図形演出
	EffectManager* m_Effects = nullptr; // 当たりの火花などを出すエフェクトの管理（Game が持つ）
	float m_SmokeSeconds[FIGHTER_COUNT] = {}; // % の煙を次に出すまでの秒数（見た目だけ）
	int m_SmokeCount[FIGHTER_COUNT] = {}; // % の煙を出した回数（何回かに1回火花も出す）
	float m_TrailSeconds[FIGHTER_COUNT] = {}; // 吹っ飛び中の煙の尾を次に出すまでの秒数（見た目だけ）
	bool m_FinishLaunched[FIGHTER_COUNT] = {}; // 決め手の当たりで吹っ飛んでいる最中か（見た目だけ。着地・場外で消す）
	KO_RECORD m_KoRecords[KO_RECORD_KEEP] = {}; // 撃破の記録（番号 % KO_RECORD_KEEP の所に入れる）
	int m_KoRecordCount = 0; // Reset からの撃破の数
	SCREEN_FLASH m_PendingFlash[FIGHTER_COUNT] = {}; // HUD へ渡す前の画面の光（描画だけ）
	float m_PendingShake[FIGHTER_COUNT] = {}; // カメラへ渡す前の画面の揺れ（描画だけ。通信の確かめに入れない）
	void PushBodies();
	void RespawnAtSafePoint(int slot);
	void UpdateEscape();
	void KeepHeldOutOfWall(int index); // つかみが外れる直前に、壁に埋まった相手を壁の手前へ戻す（つかまれていなければ何もしない）
	void SpawnHitEffects(int index, int attacker, const VEC3& direction, int frames);
	void UpdateDamageEffects(int index, float dt); // % が高い人から煙と火花を出す（見た目だけ）
	void SpawnMoveEffects(int index); // 跳んだ・着地した・ダッシュした瞬間の土ぼこりや輪（見た目だけ）
	PARTICLE_COLOR GetToyColor(int index) const; // ダミーも体の基本色で描く
	PARTICLE_COLOR GetEffectColor(int index) const; // その人の色（光の柱などに使う）
	EscapeCalc m_Escapes[FIGHTER_COUNT];
	SkinnedModel m_Models[CHARACTER_COUNT];
	Fighter m_Fighters[FIGHTER_COUNT];
	VersusCalc m_Versus;
	const Stage* m_Stage = nullptr;
	GAME_RULE m_Rule = GAME_RULE_DEBUG;
	bool m_Tutorial = false;
	float m_MapScale = 1.0f;
	SpawnCalc m_Spawn;
	const Camera* m_Cameras[FIGHTER_COUNT] = {};
	const ArmManager* m_Arms[FIGHTER_COUNT] = {};
};

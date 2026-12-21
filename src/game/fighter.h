#pragma once

#include "core/dx11.h"
#include "audio/se.h"
#include "input/actioncalc.h"
#include "physics/playercalc.h"
#include "physics/dashcalc.h"
#include "physics/dummycalc.h"
#include "physics/hitstopcalc.h"
#include "physics/knockbackcalc.h"
#include "physics/statuscalc.h"
#include "physics/tentaclecalc.h"
#include <cfloat>
#include "physics/versuscalc.h"
#include "game/character.h"
#include "render/motioncalc.h"

class Stage;
class Camera;
class ArmManager;
struct ARM_BODY_CLIP;
class FighterManager;

/// @brief そのフレームに起きた動きのきっかけ（ビットで組み合わせる。エフェクトに使う）
enum FIGHTER_MOVE_EVENT
{
	FIGHTER_MOVE_JUMP = 1 << 0, ///< 地上から跳んだ
	FIGHTER_MOVE_AIR_JUMP = 1 << 1, ///< 空中でジャンプした
	FIGHTER_MOVE_LAND = 1 << 2, ///< 軽く着地した
	FIGHTER_MOVE_LAND_HEAVY = 1 << 3, ///< 長く落ちてから重く着地した
	FIGHTER_MOVE_DASH = 1 << 4, ///< 地上でダッシュを始めた
	FIGHTER_MOVE_AIR_DASH = 1 << 5, ///< 空中でダッシュを始めた
	FIGHTER_MOVE_WALL_HIT = 1 << 6, ///< 吹っ飛び中に壁・地形にぶつかって横の速さが落ちた
};

/// @brief 人とダミー共通の1体（移動・%・吹っ飛び・保持・場外からの復活）
class Fighter
{
public:
	/// @brief ステージ・スロット・機器・最初の足元位置を設定して体を初期化する
	void Initialize(const Stage& stage, int slot, int device, const VEC3& spawn, const SkinnedModel* models);
	/// @brief 描画するキャラを設定し、変わったら待機姿勢に戻す
	void SetCharacter(CHARACTER_TYPE character);
	/// @brief 描画するキャラを取得する
	CHARACTER_TYPE GetCharacter() const { return m_Character; }
	/// @brief 人ごとの共通色を取得する（1P赤・2P青・3P水色・4P黄。範囲外は白）
	static XMFLOAT4 GetPlayerColor(int slot);
	/// @brief 最初の位置・0%・生存状態に戻す（機器の割り当てはそのまま）
	void Reset();
	/// @brief 次のリセットと復活で使う最初の足元位置と向きを設定する（今の位置は動かさない）
	/// @param spawn 足元の位置
	/// @param yaw 体の左右の向き（ラジアン。0 で +Z。省略すると 0）
	void SetSpawn(const VEC3& spawn, float yaw = 0.0f) { m_Spawn = spawn; m_SpawnYaw = yaw; }
	/// @brief ダメージと吹っ飛び速度の倍率を試合開始時に設定する
	void SetTuningScales(float damage, float knockback) { m_DamageScale = damage; m_KnockbackScale = knockback; }
	/// @brief 体を1フレーム進める（人だけカメラ・腕を渡す。ダミーはnullptr）
	/// @return このフレームの場外・復活イベント
	DUMMY_EVENT Update(const Camera* camera, const ArmManager* arms);
	/// @brief カメラ更新後、ターゲットか移動方向へ向く（保持中・吹っ飛び中・復活待ちは回らない）
	void UpdateFacing(const Camera& camera, const ArmManager& arms, const FighterManager& fighters, int slot);
	/// @brief 腕の更新後、ゲームの経過秒で描画専用のポーズを進める
	void UpdateAnimation(const ArmManager* arms, float dt);
	/// @brief 指定した場所に、腕のクリップで止めた自分の姿を薄く描く（技の案内。本人の姿勢は変えない）
	/// @param feet 描く足元の並び（後ろの要素から順に描く。近い方を前に並べる）
	/// @param count 描く数
	/// @param yaw 体の向き（ラジアン）
	/// @param clip 見せる姿勢
	/// @param hand クリップを使う手（左 0・右 1）
	/// @param alpha 濃さ（0〜1）
	void DrawGhosts(const VEC3* feet, int count, float yaw, const ARM_BODY_CLIP& clip, int hand, float alpha) const;
	/// @brief 生存している体を描く
	/// @param highlighted 強調を設定する（true：ターゲットの色、false：通常の色）
	void Draw(bool highlighted) const;
	/// @brief 描画するモデルのワールド行列（大きさ・足元・傾き・脚の向き・位置。しびれ中は震えのずれも足す）を取得する
	XMMATRIX GetModelBase() const; // モデルの大きさ・向き・足元をそろえる行列（場所と体の向きは含まない）
	XMMATRIX GetModelWorld() const;
	/// @brief アニメの腕の骨から、描画用の腕の付け根・向き・長さを取得する（描画だけに使う）
	/// @param hand 0：左手、1：右手
	/// @param shoulder 肩の骨のワールド座標を入れる先
	/// @param direction 肩から肘への単位方向を入れる先
	/// @param length 肩から手先までの骨の長さの合計を入れる先
	/// @return 取得できたら true（腕の骨がないキャラ・モデルがないときは false）
	bool GetArmBone(int hand, VEC3& shoulder, VEC3& direction, float& length) const;
	/// @brief 攻撃クリップの腕と武器の向きを、アニメの骨から取得する（描画だけに使う）
	/// @param hand 0：左手、1：右手
	/// @param arm 肩から手首への単位方向を入れる先
	/// @param weapon 手首から手先への単位方向を入れる先
	/// @param own その手が攻撃しているかを入れる先（true：その手の攻撃クリップ、false：もう一方の手の攻撃につられて動いている）
	/// @return クリップの重み（0〜1。攻撃クリップを再生していない・骨がないなら 0）
	float GetAttackArm(int hand, VEC3& arm, VEC3& weapon, bool& own) const;
	/// @brief 描画の上半身の向き（狙いの向きと、走りの傾き）を、直交する単位方向で取得する（描画だけに使う）
	/// @param up 上半身の上の方向を入れる先
	/// @param forward 上半身の前の方向を入れる先
	/// @param right 上半身の右の方向を入れる先
	void GetUpperBodyAxes(VEC3& up, VEC3& forward, VEC3& right) const;
	/// @brief 足元のワールド座標を取得する
	XMFLOAT3 GetPosition() const;
	/// @brief 足元の位置を設定する（速度はそのまま）
	void SetPosition(const XMFLOAT3& position);
	/// @brief 足元の位置を置きかえ、水平の速さを 0 にする（ワープ。接地と上下の速さはそのまま）
	void Teleport(const VEC3& position);
	/// @brief 足元を指定の位置へ移し、体の向きも変える（GAME の復活先へ置くとき。無敵などはそのまま）
	/// @param position 足元の位置
	/// @param yaw 左右の向き（ラジアン）
	void TeleportFacing(const VEC3& position, float yaw);
	/// @brief 引っぱられ中を設定する（true：通常物理を止めて速度0・空中にする、false：通常物理に戻す）
	void SetPulled(bool pulled);
	/// @brief 足元を指定の位置に置き、速さ 0 で立っている状態にする（Ｇで着地したとき）
	/// @param feet 足元の位置（床の上面）
	void PlaceOnGround(const VEC3& feet);
	/// @brief ダッシュ（ステップ）の途中か取得する
	bool IsDashing() const { return m_Dash.IsDashing(); }
	/// @brief 体の高さを取得する
	float GetHeight() const;
	/// @brief 左右の向き（ラジアン）を取得する
	float GetYaw() const { return m_Yaw; }
	/// @brief このフレームで復活したか取得する
	bool DidRespawn() const { return m_Respawned; }
	/// @brief 復活したあとの無敵時間中なら true を返す（攻撃を受けない）
	bool IsInvincible() const { return IsActive() && m_InvincibleTime > 0.0f; }
	/// @brief 無敵中の点滅で、今のフレームは体と腕を描かないなら true を返す（描画だけ）
	bool IsBlinkHidden() const;
	/// @brief 場外にした相手を設定する（復活待ちのカメラが映す）
	/// @param slot 相手のスロット番号（いなければ -1）
	void SetKoBy(int slot) { m_KoBy = slot; }
	/// @brief 場外にした相手のスロット番号を取得する（いない・復活したら -1）
	int GetKoBy() const { return m_KoBy; }
	/// @brief 復活待ち以外ならtrueを返す
	bool IsActive() const { return m_Life.GetState() == DUMMY_STATE_ACTIVE; }
	/// @brief 最後に場外になった場所（足元）を取得する（復活待ちの間だけ意味がある。IsActive() が false の間に使う）
	const VEC3& GetOutPosition() const { return m_OutPosition; }
	/// @brief 体を指定の場所に止めて置く（DEBUG の試し打ち用。速度・吹っ飛び・状態異常は消え、% は 0 になる）
	/// @param feet 置く足元
	/// @param yaw 置いたときの左右の向き（ラジアン）
	void PlaceAt(const VEC3& feet, float yaw);
	/// @brief ダメージ%をそのまま書き換える（DEBUG の試し打ち用。0 より下は 0）
	/// @param percent ダメージ%
	void SetPercent(float percent) { m_Percent = percent > 0.0f ? percent : 0.0f; }
	/// @brief 保持されているか取得する
	bool IsHeld() const { return m_HeldBy >= 0; }
	/// @brief 指定したスロットに保持されているか取得する
	bool IsHeldBy(int holder) const { return IsActive() && IsHeld() && m_HeldBy == holder; }
	/// @brief 自分を保持しているスロット番号を取得する（保持されていなければ -1）
	int GetHolder() const { return m_HeldBy; }
	/// @brief グラップリングで引っぱられているか取得する
	bool IsPulled() const { return m_Pulled; }
	/// @brief つかみが外れた直後で、触手の単押し（伸ばす）を使えない間か取得する
	bool IsTentacleTapLocked() const { return m_TentacleTapLockTime > 0.0f; }
	/// @brief 腕を操作できる状態か取得する（吹っ飛ばされた直後の一瞬と、ダメージ%に応じた何もできない間は使えず、出していた腕が中断される。そのあとは吹っ飛び中も使える）
	bool CanUseArms() const { return IsActive() && !IsHeld() && m_FlinchFrames <= 0 && m_HitstunTime <= 0.0f; }
	/// @brief 体当たりで押し合える状態か取得する（吹っ飛び・腕での跳躍・保持・復活待ちの間は押し合わない）
	bool CanPushBodies() const { return IsActive() && !IsHeld() && !m_Launched && !m_ArmBodyMotion; }
	/// @brief ヒットストップで、このフレームの動き・腕・アニメを止めているか取得する
	bool IsInHitstop() const { return m_Frozen; }
	/// @brief このフレームの動きのきっかけ（FIGHTER_MOVE_EVENT の組み合わせ）を取得する（エフェクトに使う。見た目だけ）
	int GetMoveEvents() const { return m_MoveEvents; }
	/// @brief ダッシュを始めた向きを取得する（GetMoveEvents にダッシュがあるフレームだけ意味がある）
	const VEC3& GetDashDirection() const { return m_DashDirection; }
	/// @brief 次の残像の更新で、ダッシュと同じ体の残像を置くよう頼む（ナックルの突進などで腕から毎フレーム呼ぶ。見た目だけ）
	void RequestGhosts() { m_GhostRequested = true; }
	/// @brief 今の速さ（1秒あたりの移動量）を取得する（吹っ飛び中の煙の尾に使う）
	float GetSpeed() const;
	/// @brief ヒットストップの残りのフレーム数を取得する（オンラインのずれの見張りに使う）
	int GetHitstopFrames() const { return m_Hitstop.GetFrames(); }
	/// @brief ヒットストップを始める（止まっている間に押したボタンは、動き出したフレームで押した瞬間として扱う）
	/// @param frames 止めるフレーム数（すでに止まっていれば長い方）
	/// @param shake 止まっている間、体を震わせるか（true：当てられた人、false：当てた人）
	void StartHitstop(int frames, bool shake);
	/// @brief 吹っ飛ばされている途中か取得する
	bool IsLaunched() const { return m_Launched; }
	/// @brief ダッシュ板などの移動を除き、攻撃で吹っ飛んでいるか
	bool IsKnockedBack() const { return m_Launched && !m_Boosted && IsActive(); }
	/// @brief 浮島に立っているか取得する
	bool IsOnGround() const { return m_Body.GetOnGround(); }
	/// @brief 人か CPU が操作する体か取得する（腕・カメラを持つ。ダミーは false）
	bool IsHuman() const { return m_Device != VERSUS_DEVICE_DUMMY; }
	/// @brief CPU が操作する体か取得する（画面・HUD・振動を持たない）
	bool IsCpu() const { return m_Device == VERSUS_DEVICE_CPU; }
	/// @brief 入力機器番号を取得する
	int GetDevice() const { return m_Device; }
	/// @brief ダメージ%を取得する
	float GetPercent() const { return m_Percent; }
	/// @brief 足元から作った体のカプセルを取得する
	CAPSULE GetBody() const;
	/// @brief 保持中でなければ指定スロットにつかまれ、速度と吹っ飛びを止める（成功時true）
	bool Grab(int holder);
	/// @brief 保持中の体の中心位置を設定する（所有者が違う場合は動かさない）
	void MoveHeld(int holder, const VEC3& center);
	/// @brief 指定した所有者の保持を解除する（解除できたらtrue）
	bool Release(int holder);
	/// @brief ダメージ%を足す（負のダメージは0）
	void AddDamage(float damage);
	/// @brief このフレームに受けたダメージの演出を1回だけ取り出す
	bool TakeDamageEffect();
	/// @brief 一時的な変色を除いた本人の色を取得する
	XMFLOAT4 GetBaseColor() const;
	/// @brief ダメージ%を減らす（0より下にしない。リペア）
	void Heal(float amount);
	/// @brief ダメージを足し、固定の上向き角度で吹っ飛ばす
	void Hit(const VEC3& direction, float damage, float power);
	/// @brief ダメージを足し、上下を含む指定方向へ吹っ飛ばす
	/// @param maxHitstun 何もできない時間の上限（秒）
	/// @param baseScale 0% でも飛ぶ速さ（KNOCKBACK_BASE_SPEED）にかける倍率（1 でふつう。小さいほど % 頼みになる）
	/// @return 吹っ飛ぶ速さ（1秒あたりの移動量。動けない状態なら 0）
	float Launch(const VEC3& direction, float damage, float power, float maxHitstun = FLT_MAX, float baseScale = 1.0f);
	/// @brief %を変えず、指定速度で吹っ飛ばす
	void Push(const VEC3& velocity);
	/// @brief 移動として飛ばす（ダッシュ板）。ダメージ・何もできない時間・やられの姿勢はなく、空中ジャンプ・ダッシュ・腕も使える
	/// @param velocity 飛ばす速度（1秒あたりの移動量）
	void Boost(const VEC3& velocity);
	/// @brief Boost で飛んでいる間の重力を取得する（ジャンプ台で、決めた高さまで上がる速さを求めるのに使う）
	/// @return 1秒ごとに下向きの速さが増える量
	static float GetBoostGravity();
	/// @brief 状態異常をかける（生存中だけ。残り時間は長い方、値は上書き）
	/// @param type 種類
	/// @param seconds 続く秒数
	/// @param value 遅いなら歩く速さの倍率、燃えるなら1秒あたりの %
	/// @param attacker かけた人のスロット番号（なしは -1）
	void ApplyStatus(STATUS_TYPE type, float seconds, float value, int attacker);
	/// @brief 状態異常を1フレーム進め、燃えた分を返す（復活待ちは何もしない）
	STATUS_STEP StepStatus(float dt);
	/// @brief その状態異常がかかっているか取得する
	bool IsStatus(STATUS_TYPE type) const { return IsActive() && m_Status.IsActive(type); }
	/// @brief Game が決めた今と前のフレームの入力を渡す
	void SetInput(const PLAYER_INPUT& current, const PLAYER_INPUT& previous);
	/// @brief このフレームの装備の直接選択を取得する
	ACTION_EQUIP_KEY GetEquipInput() const { return m_Input.Equip; }
	/// @brief この体に渡された移動入力を取得する
	ACTION_AXIS GetMoveInput() const;
	/// @brief フリーカメラのときの攻撃の左右の向きを取得する（左スティックを倒していればその向き、なければ体の向き）
	/// @param cameraYaw この体のカメラの左右の向き（ラジアン）
	float GetFreeAimYaw(float cameraYaw) const;
	/// @brief この体に渡されたカメラ入力を取得する
	ACTION_AXIS GetLookInput() const;
	/// @brief この体に渡されたボタンが押されているか取得する
	bool IsPress(ACTION action) const;
	/// @brief この体に渡されたボタンを押した瞬間か取得する
	bool IsTrigger(ACTION action) const;

private:
	void PlaceAtSpawn();
	void SetLaunchVelocity(const VEC3& velocity, float hitstun);
	void ClearHeld(); // つかみを外す（つかまれていたなら、触手の単押しを少しの間使えなくする）
	KNOCKBACK_PARAMS KnockbackParams() const;
	XMFLOAT3 GetStunShake() const;
	void DrawStunStars() const;
	void CancelLaunchAnimation(); // 吹っ飛び中に自分で動いたので、やられのクリップ（のけぞり・吹っ飛び）をやめる（描画だけ）
	void StartDashAnimation(bool onGround); // ダッシュのクリップを頭から見せる（描画だけ）
	PlayerBodyCalc m_Body;
	StatusCalc m_Status;
	DummyLifeCalc m_Life;
	VEC3 m_OutPosition = {};	///< 最後に場外になった場所（足元）
	VEC3 m_Spawn = {};
	float m_SpawnYaw = 0.0f; // 開始・復活のときの体の向き
	bool m_Boosted = false; // ダッシュ板で飛んでいる途中（着地したら吹っ飛びを終わらせる）
	float m_InvincibleTime = 0.0f; // 復活後の無敵の残り秒数
	int m_KoBy = -1; // 場外にした相手のスロット番号（復活待ちのカメラが映す。いなければ -1）
	bool m_DamageEffectPending = false;
	float m_Percent = 0.0f;
	float m_DamageScale = 1.0f;
	float m_KnockbackScale = 1.0f;
	bool m_StrongestHeld = false; // 最強アームを持っているか（受けるダメージと吹っ飛びが増える。Update で腕から読む）
	float GetKnockbackScale() const; // 吹っ飛ぶ速さの倍率（試合の設定 × 最強アームを持っている分）
	float m_Yaw = 0.0f;
	bool m_Launched = false;
	int m_FlinchFrames = 0; // 吹っ飛ばされた直後に腕を使えないフレーム数（出していた腕を中断させる）
	float m_HitstunTime = 0.0f; // 吹っ飛び中に何もできない残り秒数（ダメージ%が高いほど長い。吹っ飛びが終わったら 0）
	DashCalc m_Dash;
	int m_HeldBy = -1;
	float m_TentacleTapLockTime = 0.0f; // つかみが外れてから、触手の単押しを使えない残り秒数
	bool m_Pulled = false;
	bool m_Respawned = false;
	HitstopCalc m_Hitstop; // ヒットストップの残り（オンラインでも全員同じに数える）
	bool m_Frozen = false; // このフレームをヒットストップで止めたか
	float m_RecoverySway = 0.0f; // 大きな技の後隙の間、体を左右に揺らすずれ（右がプラス。見た目だけ）
	bool m_HitstopShake = false; // 止まっている間に体を震わせるか（当てられた人）
	bool m_ArmBodyMotion = false; // このフレームは腕で体を動かした。
	int m_MoveEvents = 0; // このフレームの動きのきっかけ（FIGHTER_MOVE_EVENT。見た目だけ）
	VEC3 m_DashDirection = {}; // 最後にダッシュを始めた向き（見た目だけ）
	float m_AirSeconds = 0.0f; // 足場を離れてからの秒数（重い着地を決める。見た目だけ）
	float m_GhostAges[3] = { 1.0f, 1.0f, 1.0f }; // ダッシュの残像を置いてからの秒数（見た目だけ）
	int m_GhostNext = 0; // 次に使う残像の枠
	int m_GhostFrame = 0; // 残像を置く間隔を数える
	VEC3 m_GhostPositions[3] = {}; // 残像を置いた場所（足元）
	bool m_GhostRequested = false; // 腕から残像を頼まれたか（RequestGhosts。見た目だけ）
	void UpdateGhosts(float dt); // ダッシュ中は数フレームごとに残像を置き、古い残像を薄くする
	int m_ArmActiveHands = 0;	// 前のフレームで使っていた手（左 1・右 2 のビット。使い始めを見つける）
	int m_Device = VERSUS_DEVICE_DUMMY;
	int m_Slot = 0;
	const SkinnedModel* m_Models = nullptr;
	CHARACTER_TYPE m_Character = CHARACTER_DEFAULT;
	SKINNED_POSE m_Pose;
	int m_AttackHand = -1; // 最後に攻撃クリップを再生した手（左 0・右 1。描画だけ）
	MotionCalc m_Motion; // 描画だけの脚の向き・ねじれ・傾き
	float m_LaunchAnimElapsed = 0.0f; // 吹っ飛ばされてからの秒数（描画だけ。のけぞりが終わったら進めない）
	bool m_LaunchAnimCancelled = false; // 吹っ飛び中に跳ぶ・ダッシュ・腕を使ったので、やられのクリップをやめたか（描画だけ）
	int m_AnimArmHands = 0; // 前の描画で使っていた手（左 1・右 2 のビット。吹っ飛び中の腕の使い始めを見つける。描画だけ）
	float m_DashAnimElapsed = -1.0f; // ダッシュを始めてからの秒数（描画だけ。負ならダッシュのクリップを使わない）
	bool m_DashAnimAir = false; // 空中で始めたダッシュか（描画だけ）
	float m_DashAnimYaw = 0.0f; // ダッシュの向き（描画だけ）
	PLAYER_INPUT m_Input;
	PLAYER_INPUT m_PreviousInput;
	const Stage* m_Stage = nullptr;
};

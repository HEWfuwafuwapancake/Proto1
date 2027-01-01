#pragma once

#include "core/dx11.h"
#include "game/stage.h"
#include "physics/armcostcalc.h"
#include "physics/armpresscalc.h"
#include "physics/armusecalc.h"
#include "physics/guardcalc.h"
#include "physics/scenecalc.h"
#include "physics/tuningcalc.h"
#include "render/animcalc.h"
#include "physics/vec3.h"
#include "audio/se.h"
#include <memory>

/// @brief 近接の腕（ハンマー・ナックル・刀・モーニングスター・槍）のダメージ%の倍率（各腕のダメージの値に掛ける。2026-12-07）
static constexpr float ARM_MELEE_DAMAGE_SCALE = 1.5f;
/// @brief 近接の腕（ナックル・刀・槍）の吹っ飛ばしの強さの倍率（各腕の強さの値に掛ける。ハンマー・モーニングスターには掛けない。2026-12-07）
static constexpr float ARM_MELEE_POWER_SCALE = 2.0f;

class Fighter;
class FighterManager;
class ArmManager;
class Camera;
class PlayerBodyCalc;

/// @brief 腕の種類（1段目の数字キー 1〜8 の順）
enum ARM_TYPE
{
	ARM_TYPE_TENTACLE, ///< 触手（1段目 1）
	ARM_TYPE_HAMMER, ///< ハンマー（1段目 2）
	ARM_TYPE_KNUCKLE, ///< ナックル（1段目 3）
	ARM_TYPE_LASER, ///< レーザー（1段目 4）
	ARM_TYPE_KATANA, ///< 刀（1段目 5）
	ARM_TYPE_FLAIL, ///< モーニングスター（1段目 6）
	ARM_TYPE_SPEAR, ///< 槍（1段目 7）
	ARM_TYPE_MISSILE, ///< ミサイル（1段目 8）
	ARM_TYPE_STRONGEST, ///< 最強アーム（1段目 9。GAME では残り60秒から出る最強カプセルだけで付く。耐久なし。やられたら外れる）
	ARM_TYPE_NONE, ///< 素手（装備なし）
	ARM_TYPE_COUNT ///< 腕の種類の数（装備ではない）
};

/// @brief 通常カプセルと装甲の共通色。触手・ハンマー・ナックル・レーザー・刀・モーニングスター・槍・ミサイルの順。
static constexpr XMFLOAT4 ARM_CAPSULE_COLORS[] = {
	{ 0.82f, 0.25f, 0.72f, 1.0f }, { 1.0f, 0.72f, 0.15f, 1.0f },
	{ 0.95f, 0.26f, 0.18f, 1.0f }, { 0.20f, 0.90f, 0.42f, 1.0f },
	{ 0.45f, 0.95f, 1.0f, 1.0f },
	{ 0.55f, 0.55f, 0.62f, 1.0f }, { 0.85f, 0.65f, 0.4f, 1.0f },
	{ 0.45f, 0.05f, 0.15f, 1.0f }, // ミサイル：ワインレッド（ナックルの赤より暗く）
};

/// @brief 腕ごとの色（アイコン・耐久の輪・下の線に使う。並びは ARM_TYPE と同じ）
static constexpr XMFLOAT4 ARM_THEME_COLORS[ARM_TYPE_COUNT] = {
	{ 0.85f, 0.45f, 1.0f, 1.0f },	// 触手（紫）
	{ 1.0f, 0.6f, 0.15f, 1.0f },	// ハンマー（橙）
	{ 1.0f, 0.32f, 0.3f, 1.0f },	// ナックル（赤）
	{ 0.3f, 0.92f, 1.0f, 1.0f },	// レーザー（水色）
	{ 0.85f, 0.92f, 1.0f, 1.0f },	// 刀（白銀）
	{ 0.6f, 1.0f, 0.3f, 1.0f },		// モーニングスター（黄緑）
	{ 0.4f, 0.58f, 1.0f, 1.0f },	// 槍（青）
	{ 1.0f, 0.45f, 0.72f, 1.0f },	// ミサイル（桃）
	{ 1.0f, 0.82f, 0.22f, 1.0f },	// 最強アーム（金）
	{ 0.55f, 0.55f, 0.6f, 1.0f },	// 素手（灰）
};

/// @brief 腕が使うゲームの部品への参照（所有しない）
struct ARM_LINKS
{
	FighterManager* Fighters; ///< 自分と相手の体・候補・保持・命中を受け持つ管理
	int Slot; ///< 自分のスロット番号（0〜3。相手の候補から除く）
	Camera* CameraObject; ///< 狙いと投げる向きを読み、振り向きを依頼するカメラ
	Stage* StageObject; ///< 浮島と場外の線を読み、倒れる柱に攻撃を当てるステージ
	const ArmManager* Arms; ///< 片手の残り耐久を読む腕の管理
};

/// @brief 腕が今の動作で体に見せる攻撃クリップ
struct ARM_BODY_CLIP
{
	bool Active = false; ///< 攻撃クリップを使うかを設定する（true：使う、false：使わない）
	ATTACK_CLIP Kind = ATTACK_CLIP::KatanaIai; ///< 攻撃の種類
	float Time = 0.0f; ///< クリップの再生位置の秒
	bool FullBody = false; ///< 重ねる範囲を設定する（true：全身、false：上半身だけ）
	float Legs = 1.0f; ///< FullBody のとき、下半身に重ねる重み（0〜1）
	ATTACK_CLIP Mix = ATTACK_CLIP::KatanaIai; ///< 同じ再生位置で混ぜる攻撃の種類（MixWeight が 0 なら使わない）
	float MixWeight = 0.0f; ///< Mix の重み（0〜1）
};

/// @brief 使った人の画面に見せる、大きな技の後隙（腕を使えない時間）
struct ARM_RECOVERY
{
	float Rest = 0.0f; ///< 残りの秒（後隙でなければ 0）
	float Total = 0.0f; ///< 後隙の全体の秒
};

/// @brief 片手の腕の基本クラス。左 0・右 1 を1インスタンスずつ受け持つ
class Arm
{
public:
	/// @brief すべての腕のモデルに掛ける大きさの倍率（調整用の値。キャラモデルの細い体に合わせて小さくする）
	static constexpr float MODEL_SIZE = 0.5f;
	/// @brief 派生クラスの終了処理も呼んで腕を破棄する
	virtual ~Arm() = default;
	/// @brief カメラ更新後に片手の腕を更新する
	/// @param input 単押し・長押し開始・押下中の状態
	virtual void Update(const ARM_INPUT& input) = 0;
	/// @brief 片手の腕を描画する
	virtual void Draw() = 0;
	/// @brief 表彰台の肩位置・腕と手先の向き・倍率で、装備本体だけを描く
	virtual void DrawPodium(const VEC3&, const VEC3&, const VEC3&, float) const {}
	/// @brief カプセルに飾る形を描く（基本は表彰台と同じ形）
	/// @param root 根元の位置
	/// @param dir 根元から先への向き
	/// @param size 大きさの倍率
	virtual void DrawDisplay(const VEC3& root, const VEC3& dir, float size) const { DrawPodium(root, dir, dir, size); }
	/// @brief 待機に戻す（保持している敵はダメージなしで離す）
	virtual void Reset() = 0;
	/// @brief 吹っ飛びやしびれで動作を中断する（基本は待機に戻す）
	virtual void Interrupt() { Reset(); }
	/// @brief 装備を外すときに呼ぶ（基本は待機に戻す。地面に残る攻撃は残して、外したあとも UpdateLeftover で進める）
	virtual void Unequip() { Reset(); }
	/// @brief 薄れていく半透明の部分を描画する（全員の画面に出す。奥の物を消さないよう、全員の体と腕を描いたあとに呼ぶ。基本は何もしない）
	virtual void DrawFading() const {}
	/// @brief 使っている本人の画面だけに出す案内を描画する（半透明なので、体と腕をすべて描いたあとに呼ぶ。基本は何もしない）
	virtual void DrawGuide() const {}
	/// @brief 装備していない間も、地面に残る攻撃を進める（試合中だけ。基本は何もしない）
	virtual void UpdateLeftover() {}
	/// @brief 地面に残る攻撃を描画する（装備しているかに関係なく毎回呼ぶ。基本は何もしない）
	virtual void DrawLeftover() {}
	/// @brief 地面に残る攻撃を全部消す（試合の始めとやり直し。基本は何もしない）
	virtual void ClearLeftover() {}
	/// @brief 待機以外なら true を返す
	virtual bool IsActive() const = 0;
	/// @brief 動作後も弾や遅れて効く攻撃が残っていれば true を返す（基本は false）
	virtual bool IsBusy() const { return false; }
	/// @brief 敵をつかんでいる間だけ true を返す
	virtual bool IsHolding() const = 0;
	/// @brief この腕の動作中、体の向きを止める（歩く向きへ振り向かせない）なら true を返す（基本は動作中ずっと止める）
	virtual bool LocksFacing() const { return IsActive(); }
	/// @brief この腕の動作中、もう片手の腕に新しい動作を始めさせないなら true を返す（基本は false）
	virtual bool LocksOtherHand() const { return false; }
	/// @brief 長押しが発動すると反対の手を止める技が出るなら true
	virtual bool WillLockOtherHandOnHoldTrigger() const { return false; }
	/// @brief 腕が体を動かす技を1フレーム進める（動かす腕がなければ false）
	virtual bool StepBodyMotion(PlayerBodyCalc&, bool, float) { return false; }
	/// @brief 使った人の画面に見せる後隙を取得する（基本は見せない＝残り 0）
	virtual ARM_RECOVERY GetRecovery() const { return {}; }
	/// @brief 着地したときの共通の土ぼこりの代わりに、腕が自分の演出を出すなら true を返す（見た目だけ。基本は false）
	virtual bool ReplacesLandingDust() const { return false; }
	/// @brief 単押しをすぐ受け付けられるなら true を返す（false の間の単押しは少しの間覚えておく。基本は待機中だけ）
	virtual bool CanTakeTap() const { return !IsActive(); }
	/// @brief 長押しをすぐ始められるなら true を返す（false の間は押し続けていれば待つ。基本は待機中だけ）
	virtual bool CanTakeHold() const { return !IsActive(); }
	/// @brief 長押しの最大ため時間と、その起点を取得する（基本は長押し開始時に最大）
	virtual ARM_HOLD_TIMING GetHoldTiming() const { return {}; }
	/// @brief 歩く速さの倍率を取得する（基本は 1.0、派生クラスで変更できる）
	virtual float GetMoveScale() const { return 1.0f; }
	/// @brief この腕の動作中、ジャンプをできなくするなら true を返す（基本は false）
	virtual bool BlocksJump() const { return false; }
	/// @brief この腕の動作中、ダッシュ（ステップ）をできなくするなら true を返す（基本は false）
	virtual bool BlocksDash() const { return false; }
	/// @brief 突進のワールド速度を取得する（水平のみ。突進していなければゼロ）
	virtual VEC3 GetRushVelocity() const { return {}; }
	/// @brief 今のガード（刀のワープ中の無敵など）を取得する（基本はガードなし）
	virtual GUARD GetGuard() const { return {}; }
	/// @brief 今の動作で体に見せる攻撃クリップを取得する（基本は使わない）
	virtual ARM_BODY_CLIP GetBodyClip() const { return {}; }
	/// @brief GetBodyClip の姿勢を、もう片方の手にも取らせるなら true を返す（両手で出す技。基本は false）
	virtual bool PosesBothHands() const { return false; }
	/// @brief 狙って撃つ腕が、狙う向きへ体を向けている間なら true を返す（レーザーの溜めと撃った直後。基本は false）
	virtual bool IsAiming() const { return false; }
	/// @brief 溜めの割合を取得する（0：溜め始め、1：溜めきった。溜めていなければ -1。基本は -1）
	virtual float GetAimCharge() const { return -1.0f; }
	/// @brief カメラをハードロックにしたい間なら true を返す（いつもはソフトロック。レーザーの溜め。基本は false）
	virtual bool WantsHardLock() const { return false; }
	/// @brief ハードロック中に、← → の操作で狙う相手を替えてよいなら true を返す（WantsHardLock の腕だけ見る。基本は false）
	virtual bool AllowsTargetSwitch() const { return false; }
	/// @brief 受け持つ手（左 0・右 1）を取得する
	int GetHand() const { return m_Hand; }

protected:
	/// @brief 手とゲームの部品への参照を保持する（モデルは派生クラスの生成時に読む）
	Arm(int hand, const ARM_LINKS& links) : m_Hand(hand), m_Links(links) {}

	/// @brief 耐久の減る量に試合の倍率を適用し、このフレームの消費に加える
	void ConsumeDurability(int cost);
	/// @brief 耐久が減る量の表から1欄を取得する（表はデバッグ用ウィンドウで変えられる）
	/// @param row 腕の行（ARM_COST_ROW）
	/// @param item 攻撃の列（ARM_COST_ITEM）
	int GetCost(ARM_COST_ROW row, ARM_COST_ITEM item) const;
	/// @brief 残り耐久を取得する（無制限の段だけ -1）
	int GetDurability() const;
	/// @brief 残り耐久があるか、DEBUGで0でも使えるならtrueを返す
	bool CanUse() const;
	/// @brief 今の試合に適用済みの設定を取得する
	const MATCH_TUNING& GetTuning() const;
	/// @brief プレイヤーへの参照を取得する
	Fighter& GetPlayer() const;
	/// @brief 全員の体の管理への参照を取得する
	FighterManager& GetFighters() const { return *m_Links.Fighters; }
	/// @brief 自分のスロット番号を取得する
	int GetSlot() const { return m_Links.Slot; }
	/// @brief 腕の管理への参照を取得する（もう片方の手の動きを読む）
	const ArmManager& GetArms() const { return *m_Links.Arms; }
	/// @brief カメラへの参照を取得する
	const Camera& GetCamera() const { return *m_Links.CameraObject; }
	/// @brief 通り抜けの終了方向と命中相手をカメラへ渡す
	void RequestCameraTurn(const VEC3& direction, int target) const;
	/// @brief 自分のどちらかの腕が攻撃を防いでいる（刀のワープ中など）なら true
	bool IsGuarding() const;
	/// @brief ステージへの参照を取得する
	const Stage& GetStage() const { return *m_Links.StageObject; }
	/// @brief 当たり判定に使う肩のワールド座標を取得する（共通の取付位置に GetMountOffset のずらしを足す）
	VEC3 GetShoulder() const;
	/// @brief 描画するキャラの肩のワールド座標を取得する（腕の骨があるキャラはアニメの肩の骨に付ける）
	VEC3 GetDrawShoulder() const;
	/// @brief 描画するキャラの腕のモデルの大きさの倍率を取得する（メカを 1 とする）
	float GetDrawScale() const;
	/// @brief この腕だけの取付位置のずらしを取得する（腕のモデルの肩の部分を体の取付口に合わせるため）
	/// @return X：外向き・Y：上向き・Z：前向きのずらし（m）。基本はずらしなし
	virtual VEC3 GetMountOffset() const { return {}; }
	/// @brief キャラの向きについてくる、少し外へ開いた待機方向を取得する
	/// @param pitchOffset 共通の上下角度への加算（ラジアン）
	VEC3 GetRestDirection(float pitchOffset = 0.0f) const;
	/// @brief キャラの向きの水平の単位方向を取得する
	VEC3 GetForward() const;
	/// @brief 肩からの狙いの単位方向を取得する（ロックオン中は相手の体の中心へ、いなければ画面の正面へ水平。フリーカメラでは体の向きへ水平。使い始めはスティックの向き）
	/// @param keepHeight 上下の扱いを設定する（true：相手への上下も含める、false：水平だけ）
	VEC3 GetAim(bool keepHeight) const;
	/// @brief ロックオン中の相手のスロット番号を取得する（なし・つかめない相手は -1）
	int GetAimTarget() const;
	/// @brief 腕の音（振り・発射・溜めなど）を、この腕の肩の位置で鳴らす
	/// @param id 鳴らす音
	/// @param volume 表の音量に掛ける倍率
	void PlaySe(SE_ID id, float volume = 1.0f) const;
	/// @brief 当たった音を、当てた相手の体の位置で鳴らす
	/// @param id 鳴らす音
	/// @param target 当てた相手のスロット（-1 なら肩の位置で鳴らす）
	/// @param volume 表の音量に掛ける倍率
	void PlayHitSe(SE_ID id, int target, float volume = 1.0f) const;
	/// @brief 音を決めた場所で鳴らす（爆発など）
	/// @param id 鳴らす音
	/// @param position 音の出た場所
	/// @param target 当てた相手のスロット（いなければ -1）
	/// @param volume 表の音量に掛ける倍率
	void PlaySeAt(SE_ID id, const VEC3& position, int target = -1, float volume = 1.0f) const;
	/// @brief 攻撃の当たりを探す向きを取得する（狙う相手がいれば、左右は flat のまま相手への上下の傾きを足す）
	/// @details 高台の上・下にいる相手をロックオンして攻撃したとき、相手の高さではなく足元の平面へ攻撃しないようにする
	/// @param flat 攻撃の左右の向き（上下は使わない）
	/// @return 長さ1の向き（狙う相手がいなければ flat を水平にしたもの）
	VEC3 GetStrikeDirection(const VEC3& flat) const;
	/// @brief 空中の単押しで使う上下の狙いを、ロックオンか下向きの既定角度から取得する
	VEC3 GetAerialStrikeDirection(const VEC3& flat, float defaultPitch) const;
	/// @brief 命中済みの単押しを効かせ、上からの空中攻撃ならメテオにする
	bool LaunchMeleeTap(int target, const CAPSULE& strike, const CAPSULE& body, float up, float damage, float power, float maxHitstun) const;
	/// @brief 攻撃クリップを再生している間、腕と武器の向きをアニメの骨の向きへ寄せる（描画だけ）
	/// @param arm 腕の単位方向（コードで決めた向きを渡し、結果を受け取る）
	/// @param weapon 武器の単位方向（コードで決めた向きを渡し、結果を受け取る）
	void BlendClipPose(VEC3& arm, VEC3& weapon) const;
	/// @brief モデルのない腕の仮の形として、肩から円柱を描く
	/// @param direction 腕の単位方向
	/// @param length 腕の長さ
	/// @param color 色（RGBA）
	/// @return 手の位置（円柱の終わり）
	VEC3 DrawStubArm(const VEC3& direction, float length, const XMFLOAT4& color) const;
	/// @brief 爆心から半径の中の相手を全部、外へ吹っ飛ばす（自分には当たらない）
	/// @param center 爆心
	/// @param radius 爆発の半径
	/// @param damage 足すダメージ%
	/// @param power 吹っ飛ばす強さ
	/// @param up 外への水平の単位方向に足す上向きの量
	/// @param affected 効果が入った相手の数を書く先（不要なら nullptr）
	/// @param maxHitstun 当たった相手の何もできない時間の上限（秒）
	/// @param baseScale 0% でも飛ぶ速さにかける倍率（1 でふつう。小さいほど % 頼みになる）
	/// @return 範囲に入った相手の数
	int Explode(const VEC3& center, float radius, float damage, float power, float up, int* affected = nullptr,
		float maxHitstun = FLT_MAX, float baseScale = 1.0f) const;
	/// @brief 攻撃の範囲に入った柱（コロシアムの倒れる柱）に、耐久を減らす攻撃を当てる（柱のないマップでは何もしない）
	/// @details 相手の体と同じ範囲の判定（AreaCalcIn〜・CollisionCapsuleCapsule など）に、柱の当たりのカプセルを渡して使う。
	///          同じ手の攻撃は、同じ柱に続けて当たらない（1振りで1回）
	/// @param inside 柱の当たりのカプセルを受け取り、攻撃の範囲に入っていれば true を返す関数
	/// @param damage 柱の耐久を減らす量（相手に入れるダメージ%と同じ値を渡す）
	/// @param direction 攻撃の進む向き（耐久が尽きたら、水平にしたこの向きへ倒れる）
	template <typename Inside>
	void StrikePillars(Inside inside, float damage, const VEC3& direction) const
	{
		StrikePillarsBy(inside, damage, [&](const CAPSULE&) { return direction; });
	}
	/// @brief 攻撃の範囲に入った柱に、中心から外へ倒れる攻撃を当てる（爆発・回転など、まわり全部に当たる攻撃）
	/// @param inside 柱の当たりのカプセルを受け取り、攻撃の範囲に入っていれば true を返す関数
	/// @param damage 柱の耐久を減らす量
	/// @param center 攻撃の中心（柱はこの点から外の向きへ倒れる）
	template <typename Inside>
	void StrikePillarsOutward(Inside inside, float damage, const VEC3& center) const
	{
		StrikePillarsBy(inside, damage, [&](const CAPSULE& body) { return Vec3Sub(Vec3Scale(Vec3Add(body.Start, body.End), 0.5f), center); });
	}
	/// @brief 持ち主が場外にいるかを調べる（足元がいちばん低い床より下か、真下に床がない）
	/// @return 場外にいれば true
	bool IsOffStage() const;
	/// @brief 着地で出す衝撃波（着地点から地面に沿って広がる攻撃）を、出してよい床かを調べる
	/// @details 乗ると移動させられる床（ダッシュ板・ジャンプ台）では、後隙の間に運ばれて隙がなくなるので出さない。
	///          着地で衝撃波を出す技は、どの腕でもこれを確かめてから出す
	/// @param feet 着地した足元の位置
	/// @return 出してよければ true
	bool CanEmitLandingWave(const VEC3& feet) const;
	/// @brief 線（太さのあるカプセル）にかかる柱に攻撃を当てる（突き・光線・通り道など。柱のないマップでは何もしない）
	/// @param line 攻撃の線
	/// @param damage 柱の耐久を減らす量
	/// @param direction 攻撃の進む向き
	void StrikePillarsOnLine(const CAPSULE& line, float damage, const VEC3& direction) const
	{
		StrikePillars([&](const CAPSULE& body) { return CollisionCapsuleCapsule(line, body).Hit; }, damage, direction);
	}
	/// @brief 色の選択を設定する（true：効いている色、false：装甲の基本色）
	/// @return 選んだ色（RGBA）
	XMFLOAT4 GetColor(bool active) const;
	/// @brief モデルの -Y を始点から終点へ向け、長さ・太さ・色・ひねりを指定して描く
	/// @param down モデルの -Z（吸盤側）をなるべく向ける方向（腕と平行なら補助の軸で決める）
	void DrawPiece(int model, VEC3 start, VEC3 end, float sourceLength, float thickness, const XMFLOAT4& color, float roll = 0.0f,
		const VEC3& down = { 0.0f, -1.0f, 0.0f }) const;
	/// @brief モデルの -Y を指定の向きへ向け、元の長さのまま描いて、先の位置を返す（読み込み失敗なら円柱で代わりに描く）
	/// @param model モデルの番号（失敗は -1）
	/// @param start つなぐ所
	/// @param direction 向ける単位方向
	/// @param sourceLength モデルの -Y の長さ（cm）
	/// @param scale cm からゲーム単位への倍率
	/// @param color 色（RGBA）
	/// @param roll 長さ方向のひねり（ラジアン）
	/// @return モデルの先の位置
	VEC3 DrawAlong(int model, const VEC3& start, const VEC3& direction, float sourceLength, float scale,
		const XMFLOAT4& color, float roll = 0.0f) const;
	/// @brief 水平の円の上に小さな球を並べて、当たる範囲を見せる
	/// @param center 円の中心
	/// @param radius 円の半径
	/// @param color 色（RGBA）
	void DrawRangeRing(const VEC3& center, float radius, const XMFLOAT4& color) const;
	/// @brief 片手用の OBJ を読む（右手だけ X を鏡写しにする。失敗は -1）
	int LoadModel(const char* path) const;
	/// @brief この腕を使う人のパッドを振動させる（キーボードの人には出力しない）
	void Rumble(float smallMotor, float largeMotor, float seconds) const;

private:
	friend class ArmManager;
	VEC3 GetShoulderAt(const VEC3& offset) const;
	// 範囲に入った立っている柱に、柱ごとの向き（direction(柱の当たり)）で攻撃を当てる。元は「スロット × 2 ＋ 手」。
	template <typename Inside, typename Direction>
	void StrikePillarsBy(Inside inside, float damage, Direction direction) const
	{
		const PillarCalc& pillars = m_Links.StageObject->GetPillars();
		for (int i = 0; i < pillars.GetCount(); ++i) {
			CAPSULE body;
			if (pillars.GetBody(i, body) && inside(body)) m_Links.StageObject->HitPillar(i, GetSlot() * 2 + m_Hand, GetSlot(), damage, direction(body));
		}
	}
	XMFLOAT4 m_ArmorColor{};
	int m_Hand;
	ARM_LINKS m_Links;
	int m_Used = 0;
};

/// @brief 左右の装備と全種類の腕の寿命・更新・描画を管理する
class ArmManager
{
public:
	/// @brief 自分のスロットと体の管理を受け取り、左右とも触手を装備する（体の初期化後）
	void Initialize(Stage& stage, FighterManager& fighters, int slot, Camera& camera);
	/// @brief 腕の処理を終了し、保持している敵を離す
	void Finalize(void);
	/// @brief 左右の腕を待機に戻す（装備はそのまま。時間切れ・やり直し用）
	void Reset(void);
	/// @brief 試合開始や復活に備えて腕を戻す（GAME は素手、DEBUG は素手だけ触手にする）
	void ResetForMatch(GAME_RULE rule, const MATCH_TUNING& tuning);
	/// @brief 今の試合に適用済みの設定を取得する
	const MATCH_TUNING& GetTuning() const { return m_Tuning; }
	/// @brief 耐久が減る量の表を設定する（オフラインはデバッグ用ウィンドウの表、オンラインははじめの表）
	void SetCosts(const ARM_COST_TABLE& costs) { m_Costs = costs; }
	/// @brief 耐久が減る量の表を取得する
	const ARM_COST_TABLE& GetCosts() const { return m_Costs; }
	/// @brief 両手を触手に戻し、十字キーの手の選択も左手に戻す（オンラインを始めるとき。相手と装備をそろえる）
	void ResetEquip(void);
	/// @brief 拾った腕を空いている左手、次に右手へ装備し、耐久100を入れる（装備できたら true）
	bool TryEquipPickup(ARM_TYPE type);
	/// @brief 練習では両手が埋まっていても右腕を交換できる。最強を選ぶと両手に装備する
	void EquipTutorial(ARM_TYPE type);
	/// @brief 装備中の腕がこのフレームに受け付けた単押し・長押しを取得する
	const ARM_INPUT& GetAttackInput() const { return m_AttackInput; }
	/// @brief 最強カプセルを拾ったとき、両手の腕を種類や耐久に関係なく最強アームに替える（GAME だけ。替えたら true）
	bool TryEquipStrongest();
	/// @brief 場外から復活したときに腕を戻す（ResetForMatch と同じく素手にする。最強アームも残さない）
	void ResetForRespawn();
	/// @brief やられたとき、最強アームを外して両手を素手にする（GAME で最強アームを持っているときだけ。外したら true）
	bool DropStrongest();
	/// @brief その手の腕が耐久を持たず壊れない（最強アーム）なら true を返す（範囲外は false）
	bool IsUnbreakable(int hand) const;
	/// @brief DEBUG では装備を切り替え、試合中は左手・右手の順に更新する（カメラとキャラの向きの更新後）
	/// @param playing 腕の更新を設定する（true：試合中として更新、false：装備切り替えだけ）
	void Update(bool playing);
	/// @brief 通常移動の代わりに腕で体を動かし、腕が移動を担当したら true
	bool StepBodyMotion(PlayerBodyCalc& body, const Fighter& player, float dt) const;
	/// @brief 左右の腕のうち、残りの長い方の後隙を取得する（どちらも後隙でなければ残り 0）
	ARM_RECOVERY GetRecovery() const;
	/// @brief 左右どちらかの腕が、着地の共通の土ぼこりの代わりに自分の演出を出すなら true を返す
	bool ReplacesLandingDust() const;
	/// @brief 左手・右手の順に装備している腕を描画する
	void Draw(void) const;
	/// @brief 装備している腕の、薄れていく半透明の部分を描画する（全員の体と腕を描いたあとに呼ぶ）
	void DrawFading() const;
	/// @brief 装備している腕の、使っている本人の画面だけに出す案内を描画する（全員の体と腕を描いたあとに呼ぶ）
	void DrawGuide() const;
	/// @brief どちらかの腕が効いているか（待機以外なら true）
	bool IsActive(void) const;
	/// @brief 効いている手をビットで取得する（左 1・右 2。どちらも待機なら 0）
	int GetActiveHands(void) const;
	/// @brief 描画に使う手を取得する（左0・右1・なし-1。後から攻撃を始めた手を優先）
	int GetActiveHand() const;
	/// @brief 片手の装備の攻撃で、体に重ねる描画クリップを取得する
	/// @param hand 左 0・右 1
	/// @return 攻撃クリップの指定（手が範囲外なら使わない指定）
	ARM_BODY_CLIP GetBodyClip(int hand) const;
	/// @brief どちらかの腕が敵をつかんでいるか（保持中なら true）
	bool IsHolding(void) const;
	/// @brief 左右どちらかの装備が、体の向きを止めているなら true を返す（触手でつかんでいる間は止めない）
	bool LocksFacing(void) const;
	/// @brief どちらかの腕が狙って撃つ向きへ体を向けているか（レーザーの溜めと撃った直後なら true）
	bool IsAiming(void) const;
	/// @brief 左右の溜めの割合の大きいほうを取得する（0〜1。どちらも溜めていなければ -1。カメラを肩越しに寄せ、レティクルのゲージに使う）
	float GetAimCharge(void) const;
	/// @brief 片手の長押しのため技の、ためた割合を取得する（HUD のためゲージに使う）
	/// @param hand 左 0・右 1
	/// @return 0（ため始め）〜1（最大まで溜めた）。ため段階のない腕・構えていない・レーザー（レティクルの輪で見せる）は -1
	float GetHoldCharge(int hand) const;
	/// @brief 左右どちらかの装備が、カメラをハードロックにしたいなら true を返す
	bool WantsHardLock(void) const;
	/// @brief ハードロックを求めている腕が、← → の操作で相手を替えることを許しているなら true を返す
	bool AllowsTargetSwitch(void) const;
	/// @brief 左右の装備している腕のガードの強いほうを取得する
	GUARD GetGuard() const;
	/// @brief 左右の装備している腕の、歩く速さの倍率の小さいほうを取得する
	float GetMoveScale() const;
	/// @brief 左右どちらかの装備が、ジャンプをできなくしているなら true を返す
	bool BlocksJump() const;
	/// @brief 左右どちらかの装備が、ダッシュ（ステップ）をできなくしているなら true を返す
	bool BlocksDash() const;
	/// @brief 左右の装備の突進速度を取得する（両手なら後から使った手を優先）
	VEC3 GetRushVelocity() const;
	/// @brief 片手の装備を取得する
	/// @param hand 左 0・右 1
	/// @return 装備している種類。手が範囲外なら ARM_TYPE_COUNT
	ARM_TYPE GetType(int hand) const;
	/// @brief カプセル用に装備と同じ右腕を参照する（攻撃や装備変更は行わない）
	const Arm& GetDisplayArm(ARM_TYPE type) const { return *m_Arms[1][type]; }
	/// @brief 結果用に現在の装備を参照する。腕本体の寿命は管理クラスと同じ。
	const Arm* GetPodiumArm(int hand) const
	{
		const ARM_TYPE type = GetType(hand);
		return type < ARM_TYPE_COUNT ? m_Arms[hand][type].get() : nullptr;
	}
	/// @brief 片手の残り耐久を取得する（無制限の段だけ -1、範囲外は 0）
	int GetDurability(int hand) const;
	/// @brief 残り耐久を0〜100へ収めて設定する（待機中のGAMEの腕が0なら素手になる）
	void SetDurability(int hand, int value);
	/// @brief その手の腕を使える耐久があるか、DEBUGで壊れないならtrueを返す（範囲外はfalse）
	bool CanUseArm(int hand) const;
	/// @brief DEBUGのルールならtrueを返す（耐久は減るが壊れない）
	bool IsDebug() const { return m_Rule == GAME_RULE_DEBUG; }

	/// @brief 十字キーで選んでいる手を取得する（左 0・右 1）
	int GetSelectedHand() const { return m_SelectedHand; }
	/// @brief 片手の最後の装備変更の向きを取得する（左 0・右 1、次・直接選択 +1、前 -1）
	int GetChangeDirection(int hand) const;
	/// @brief 片手の腕が耐久切れで壊れた回数を取得する（HUD が壊れた瞬間を見つけるための描画専用。通信のハッシュには含めない）
	/// @param hand 左 0・右 1
	/// @return 起動してからの回数（範囲外は 0）
	int GetBreakCount(int hand) const { return hand >= 0 && hand < 2 ? m_BreakCounts[hand] : 0; }
#ifdef _DEBUG
	/// @brief 撮影用（Debug だけ）：ルールに関係なく、左右の腕を直接替える
	/// @param left 左手の腕（素手は ARM_TYPE_NONE）
	/// @param right 右手の腕
	void DebugSetTypes(ARM_TYPE left, ARM_TYPE right) { ChangeType(0, left); ChangeType(1, right); }
#endif

private:
	void ChangeType(int hand, int next, int direction = 1);
	bool IsDurabilityLocked() const;
	bool CanBreak() const;
	void UpdateEquip(const Fighter& player);
	void BreakExhaustedArm(int hand);
	void SpawnBreakEffects(int hand, const VEC3& direction); // 腕が壊れた所に破片と白い光を出す（見た目だけ）
	void UpdateWearEffects(float dt); // 耐久が残りわずかな腕から、ときどき煙と火花を出す（見た目だけ）
	void PlayOwnSe(SE_ID id) const; // 腕の破壊の音を、自分の体の位置で鳴らす
	int GetOtherHandLock(const Fighter& player, float dt) const;
	ARM_LINKS m_Links = {};
	GAME_RULE m_Rule = GAME_RULE_DEBUG;
	MATCH_TUNING m_Tuning = TuningCalcDefault();
	ARM_COST_TABLE m_Costs = ArmCostCalcDefault();
	int m_SelectedHand = 0;
	int m_LastActiveHand = -1;
	int m_LastBodyHand = -1; // 後から攻撃を始めた手（描画だけ。突進速度の選択とは分ける）
	int m_ChangeDirections[2] = { 1, 1 };
	ARM_TYPE m_Types[2] = { ARM_TYPE_TENTACLE, ARM_TYPE_TENTACLE };
	// 左右それぞれ全種類を起動時に作る。装備切り替えでは作り直さない。
	std::unique_ptr<Arm> m_Arms[2][ARM_TYPE_COUNT];
	ArmPressCalc m_Presses[2];
	ARM_INPUT m_AttackInput{};
	ArmUseCalc m_Uses[2];
	float m_WearSeconds[2] = {}; // 耐久わずかの煙を次に出すまでの秒数（見た目だけ）
	int m_WearCount[2] = {}; // 耐久わずかの煙を出した回数（何回かに1回火花も出す）
	bool m_WearWarned[2] = {}; // 耐久わずかの音を鳴らしたか（耐久が戻るか腕が変わるまで1回だけ）
	int m_BreakCounts[2] = {}; // 耐久切れで壊れた回数（描画だけ。HUD の壊れる演出に使う）
};

/// @brief 腕の日本語名を取得する（範囲外は「不明」）
const char* ArmGetName(ARM_TYPE type);
/// @brief 腕のアイコンの画像のパスを取得する（素手・範囲外は nullptr）
const char* ArmGetIconFile(ARM_TYPE type);

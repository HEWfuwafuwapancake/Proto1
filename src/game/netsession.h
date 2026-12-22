#pragma once

#include "net/netsocket.h"
#include "net/sessioncalc.h"
#include <chrono>

/// @brief Gameが所有するUDP接続・機器選択・入力採取（計算はSessionCalcに任せる）
class NetSession
{
public:
	/// @brief 前の接続を閉じて設定から準備する（何度でも呼べる。失敗時はオフラインで false）
	bool Initialize(const NET_OPTIONS& options, CHARACTER_TYPE character = CHARACTER_DEFAULT,
		GAME_RULE rule = GAME_RULE_DEBUG);
	/// @brief UDP接続・機器選択を閉じてオフラインへ戻す（エラーの説明は残す）
	void Finalize();
	/// @brief 受信・ロビーの機器選択・未採取の入力の固定・再送を行う（待たない）
	void Update();
	/// @brief 時刻を更新して受信し、ホストは新しくそろった入力だけをすぐ配る
	void Poll();
	/// @brief 全員の入力が届いたら1フレームを取り出す
	bool TakeFrame(LOCKSTEP_FRAME& frame);
	/// @brief このオブジェクトのTakeFrameで進んだフレームの合計を取得する（接続し直しても保つ）
	uint64_t GetAdvancedFrames() const { return m_AdvancedFrames; }
	/// @brief 実行直後の全4体の状態を渡し、60フレームごとにずれを見張る
	void RecordChecksum(int32_t frame, const LOCKSTEP_STATE (&states)[FIGHTER_COUNT]);
	/// @brief 接続を保ってロビーへ戻る
	void ReturnToLobby() { m_Calc.ReturnToLobby(); }
	/// @brief ロビーで自分の準備OKを取り消す（接続・選んだ機器はそのまま。もう一度決定すれば準備OKに戻る）
	/// @return 取り消したら true（準備OKでなかった・試合中なら false）
	bool CancelReady() { return m_Calc.CancelReady(); }
	/// @brief 自分が準備OK（機器選択済み）か取得する
	bool IsLocalReady() const { return m_Calc.IsLocalReady(); }
	/// @brief オンライン接続を開いているか取得する
	bool IsOnline() const { return m_Options.Mode != NET_MODE_LOCAL; }
	/// @brief この PC がホストとして接続中か取得する
	bool IsHost() const { return m_Options.Mode == NET_MODE_HOST; }
	/// @brief ホストの IPv4 一覧を取得する（区切りは " / "）
	const std::string& GetAddresses() const { return m_Addresses; }
	/// @brief ロックステップ中か取得する
	bool IsRunning() const { return m_Calc.IsRunning(); }
	/// @brief 自分のスロットを取得する（未接続は-1）
	int GetLocalSlot() const { return m_Calc.GetLocalSlot(); }
	/// @brief 自分が選んだ機器を取得する（未選択は-1）
	int GetLocalDevice() const { return m_Device; }
	/// @brief 接続済みスロットのビットを取得する
	uint8_t GetMask() const { return m_Calc.GetMask(); }
	/// @brief 入力が届かなくなった（切れた）スロットのビットを取得する
	uint8_t GetDisconnectedMask() const { return m_Calc.GetDisconnectedMask(); }
	/// @brief 機器選択済みスロットのビットを取得する
	uint8_t GetReadyMask() const { return m_Calc.GetReadyMask(); }
	/// @brief ロビーで自分のキャラを左右へ切り替える（試合中は無視）
	/// @param direction 切り替える向き（左 -1、右 +1、なし 0）
	void CycleLocalCharacter(int direction);
	/// @brief ホストがロビーで試合のルールを切り替える（参加側・試合中は無視。毎回送り直す状態通知で参加側へ届く）
	/// @param direction 切り替える向き（左 -1、右 +1、なし 0）
	void CycleRule(int direction);
	/// @brief ロビーで共有したキャラを取得する（スロットは 0〜3）
	CHARACTER_TYPE GetCharacter(int slot) const { return m_Calc.GetCharacter(slot); }
	/// @brief ホストが選んだ試合のルールを取得する
	GAME_RULE GetRule() const { return m_Calc.GetRule(); }
	/// @brief ホストから共有された試合の設定を取得する
	const MATCH_TUNING& GetTuning() const { return m_Calc.GetTuning(); }
	/// @brief ホストのロビーでだけ次の試合の設定を変更する（範囲外は無視）
	void SetTuning(const MATCH_TUNING& tuning) { m_Calc.SetTuning(tuning); }
	/// @brief ホストが配った乱数の種を取得する
	uint32_t GetSeed() const { return m_Calc.GetSeed(); }
	/// @brief 全員で共有している今の試合の番号を取得する
	uint32_t GetRound() const { return m_Calc.GetRound(); }
	/// @brief タイトルバーに表示する接続状態を取得する
	std::string GetStatusText() const;
	/// @brief VS の版の違い・ずれ（DESYNC）の表示を取得する（タイトルバーの先頭に出す。どちらもなしは空）
	std::string GetDesyncText() const;
	/// @brief 画面左上用の警告（日本語）を取得する（ずれ・VS の版を改行で区切る。オフライン・警告なしは空）
	std::string GetCornerWarningText() const;
	/// @brief 起動失敗の説明を取得する
	const std::string& GetError() const { return m_Error; }

private:
	void Receive();
	void ReceiveNow(bool relay);
	void Send(const NET_ADDRESS& address, const SESSION_MESSAGE& message);
	void ReportDesync();
	static const char* FailureText(SESSION_FAILURE failure);
	NET_OPTIONS m_Options;
	NetSocket m_Socket;
	SessionCalc m_Calc;
	NET_ADDRESS m_Peers[FIGHTER_COUNT];
	int m_Device = -1;
	std::string m_Addresses;
	std::string m_Error;
	std::chrono::steady_clock::time_point m_Started;
	int32_t m_ReportedDesync = -1;
	uint64_t m_AdvancedFrames = 0;
	uint32_t m_HeldButtons = 0; // 試合の開始前から押し続けていて、離すまで送らないボタン。
};

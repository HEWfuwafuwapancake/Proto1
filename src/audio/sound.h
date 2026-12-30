#pragma once

#include <vector>
#include "audio/soundslots.h"

struct IXAudio2;
struct IXAudio2MasteringVoice;

/// @brief XAudio2 の出力先、WAV データ、再生中の音を所有する。ゲームからは se.h を使う。
class SoundEngine
{
public:
	/// @brief 出力先を開かずに再生枠を準備する。
	SoundEngine();
	/// @brief 明示的に終了していない場合も再生中の音から順に解放する。
	~SoundEngine();
	SoundEngine(const SoundEngine&) = delete;
	SoundEngine& operator=(const SoundEngine&) = delete;

	/// @brief XAudio2 と出力先（マスターボイス）を作る（CoInitializeEx のあとに呼ぶ）
	/// @return 作れたら true（失敗しても、ほかの関数は何もしないだけなので続けてよい）
	bool Initialize(void);

	/// @brief 鳴っている音を全部止め、読み込んだ音と XAudio2 を解放する
	void Finalize(void);

	/// @brief 鳴り終わった音の後片づけをする（毎フレーム呼ぶ）
	void Update(void);

	/// @brief WAV ファイル（非圧縮の PCM）を読み込む
	/// @param path ファイルのパス（実行するフォルダから。日本語のフォルダ名でもよい）
	/// @return 音の番号（読めなかったら -1）
	int Load(const char* path);

	/// @brief 読み込んだ音を最初から1回鳴らす
	/// @param sound Load で受け取った音の番号（-1 なら何もしない）
	/// @param volume 音量（1.0 で元の大きさ）
	/// @param pitch 再生の速さ（1.0 で元のまま。小さくすると低く・ゆっくりになる）
	/// @param panned 左右を指定するか（true：pan で左右を配る、false：素材のまま鳴らす）
	/// @param pan 左右（-1：左、0：真ん中、+1：右。panned が true のときだけ使う）
	/// @return 鳴らした音の番号（止めるときに使う。鳴らせなかったら -1）
	int Play(int sound, float volume = 1.0f, float pitch = 1.0f, bool panned = false, float pan = 0.0f);

	/// @brief 環境音・曲を専用の枠で繰り返して鳴らす（その枠で前に鳴っていた音は止める）
	/// @param sound Load で受け取った音の番号（-1 なら鳴らさない）
	/// @param volume 音量（1.0 で元の大きさ）
	/// @param slot 使う枠（SoundSlots::AMBIENT か SoundSlots::MUSIC）
	/// @param intro 先に1回だけ鳴らす音の番号（終わると切れ目なく sound の繰り返しへ続く。-1・形式が違うときは鳴らさない）
	/// @return 鳴らした音の番号（鳴らせなかったら -1）
	int PlayBackground(int sound, float volume, int slot, int intro = -1);

	/// @brief 鳴らしている音の大きさと左右を変える（溜め・回転など、鳴っている間に動く音に使う）
	/// @param voice Play で受け取った番号（鳴り終わっていれば何もしない）
	/// @param volume 音量
	/// @param pan 左右（-1：左、0：真ん中、+1：右）
	void SetMix(int voice, float volume, float pan);

	/// @brief 鳴らしている音の大きさだけを変える（左右はそのまま）
	/// @param voice Play・PlayBackground で受け取った番号（鳴り終わっていれば何もしない）
	/// @param volume 音量
	void SetVolume(int voice, float volume);

	/// @brief 鳴らしている音を止める（鳴り終わった・-1 なら何もしない）
	/// @param voice Play で受け取った番号
	void Stop(int voice);

	/// @brief 鳴らしている音がまだ鳴っているか
	/// @param voice Play で受け取った番号
	/// @return 鳴っていれば true
	bool IsPlaying(int voice) const;

	/// @brief 鳴らしている音を全部止める（シーンを切り替えるときなど）
	void StopAll(void);

	/// @brief 全体の音量を設定する
	/// @param volume 音量（1.0 で元の大きさ、0 で無音）
	void SetMasterVolume(float volume);

	/// @brief 音を出さないかを設定する（true：出さない（全体の音量を覚えたまま無音にする）、false：全体の音量で出す）
	/// @details --no-input・--ai-test のときに使う。鳴らす処理そのものは今まで通り動く（ゲームの動きは変わらない）
	void SetMuted(bool muted);

private:
	struct Clip;
	struct Voice;
	void DestroySlot(int index);
	void ApplyPan(const Voice& slot, float pan);
	static bool IsFinished(const Voice& slot);
	int PlayClip(int sound, float volume, float pitch, bool panned, float pan, int backgroundSlot, int intro);
	void ApplyVolume();

	IXAudio2* m_XAudio = nullptr;
	IXAudio2MasteringVoice* m_Master = nullptr;
	std::vector<Clip> m_Clips;
	std::vector<Voice> m_Voices;
	SoundSlots m_Slots;
	int m_OutputChannels = 2;
	float m_MasterVolume = 1.0f;
	bool m_Muted = false;
	float m_MonoDefault = 0.7071f;
};

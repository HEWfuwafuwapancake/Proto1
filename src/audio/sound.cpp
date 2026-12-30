#include "audio/sound.h"

#include <Windows.h>
#include <xaudio2.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include "audio/wavcalc.h"
#include "audio/sespatialcalc.h"
#include "core/debug_ostream.h"

#pragma comment (lib, "xaudio2.lib")

/*------------------------------------------------------------------------------
	調整用の値
------------------------------------------------------------------------------*/
// ゲーム全体の音の大きさ（オプションの「全体」が 100% のときの倍率。音が重なっても割れにくくする余裕にもなる）
static constexpr float OUTPUT_VOLUME = 0.5f;

/// 読み込んだ1つの音（ファイルの中身をそのまま持ち、波形はその中を指す）
struct SoundEngine::Clip
{
	std::vector<uint8_t> File;
	WAVEFORMATEX Format{};
	size_t DataOffset = 0;
	size_t DataSize = 0;
};

/// 鳴らしている1つの音
struct SoundEngine::Voice
{
	IXAudio2SourceVoice* Source = nullptr;
	int Channels = 1; // 鳴らしている音のチャンネル数（左右を配るときに使う）
};

SoundEngine::SoundEngine() : m_Voices(SoundSlots::COUNT) {}

SoundEngine::~SoundEngine()
{
	Finalize();
}

void SoundEngine::DestroySlot(int index)
{
	auto& slot = m_Voices[index];
	if (slot.Source) slot.Source->DestroyVoice();
	slot.Source = nullptr;
	m_Slots.Release(index);
}

// 左右を配る。モノラルの音はそのまま、ステレオの音は左右を混ぜてから配る（真ん中では今までと同じ大きさ）。
// 出力先が1チャンネル・3チャンネル以上の素材は配らない（音量だけ変える）。
void SoundEngine::ApplyPan(const Voice& slot, float pan)
{
	if (slot.Source == nullptr || m_Master == nullptr || m_OutputChannels < 2 || slot.Channels > 2) return;
	float left = 0.0f, right = 0.0f;
	SeSpatialCalcPanGains(pan, left, right);
	const int source = slot.Channels;
	std::vector<float> matrix(static_cast<size_t>(source * m_OutputChannels), 0.0f);
	// 行列は「出力のチャンネル × 素材のチャンネル数 + 素材のチャンネル」の並び。
	const float scale = source == 1 ? m_MonoDefault * 1.41421356f : 0.70710678f;
	for (int c = 0; c < source; ++c) {
		matrix[0 * source + c] = left * scale;
		matrix[1 * source + c] = right * scale;
	}
	slot.Source->SetOutputMatrix(nullptr, source, m_OutputChannels, matrix.data());
}

bool SoundEngine::IsFinished(const Voice& slot)
{
	if (slot.Source == nullptr) return true;
	XAUDIO2_VOICE_STATE state{};
	slot.Source->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
	return state.BuffersQueued == 0;
}

bool SoundEngine::Initialize(void)
{
	if (m_XAudio) return true;
	m_MonoDefault = 0.7071f;
	if (FAILED(XAudio2Create(&m_XAudio, 0, XAUDIO2_DEFAULT_PROCESSOR))) {
		m_XAudio = nullptr;
		hal::dout << "音：XAudio2 を作れませんでした（音なしで続けます）" << std::endl;
		return false;
	}
	if (FAILED(m_XAudio->CreateMasteringVoice(&m_Master))) {
		m_XAudio->Release();
		m_XAudio = nullptr;
		m_Master = nullptr;
		hal::dout << "音：出力先の機器がありません（音なしで続けます）" << std::endl;
		return false;
	}
	XAUDIO2_VOICE_DETAILS details{};
	m_Master->GetVoiceDetails(&details);
	m_OutputChannels = static_cast<int>(details.InputChannels);
	ApplyVolume();
	// 左右を指定しないときのモノラルの配り方を調べ、左右を配るときも真ん中では同じ大きさにする。
	WAVEFORMATEX mono{};
	mono.wFormatTag = WAVE_FORMAT_PCM;
	mono.nChannels = 1;
	mono.nSamplesPerSec = 44100;
	mono.wBitsPerSample = 16;
	mono.nBlockAlign = 2;
	mono.nAvgBytesPerSec = 44100 * 2;
	IXAudio2SourceVoice* probe = nullptr;
	if (m_OutputChannels >= 2 && SUCCEEDED(m_XAudio->CreateSourceVoice(&probe, &mono))) {
		std::vector<float> matrix(static_cast<size_t>(m_OutputChannels), 0.0f);
		probe->GetOutputMatrix(nullptr, 1, m_OutputChannels, matrix.data());
		if (matrix[0] > 0.0f) m_MonoDefault = matrix[0];
		probe->DestroyVoice();
	}
	return true;
}

void SoundEngine::Finalize(void)
{
	StopAll();
	if (m_Master) { m_Master->DestroyVoice(); m_Master = nullptr; }
	if (m_XAudio) { m_XAudio->Release(); m_XAudio = nullptr; }
	m_Clips.clear();
}

void SoundEngine::Update(void)
{
	for (int i = 0; i < SoundSlots::COUNT; ++i) {
		if (m_Voices[i].Source && IsFinished(m_Voices[i])) DestroySlot(i);
	}
}

int SoundEngine::Load(const char* path)
{
	if (!m_XAudio) return -1;
	FILE* file = nullptr;
	if (fopen_s(&file, path, "rb") != 0 || file == nullptr) {
		hal::dout << "音：開けません " << path << std::endl;
		return -1;
	}
	Clip clip;
	fseek(file, 0, SEEK_END);
	const long size = ftell(file);
	fseek(file, 0, SEEK_SET);
	if (size > 0) {
		clip.File.resize(static_cast<size_t>(size));
		if (fread(clip.File.data(), 1, clip.File.size(), file) != clip.File.size()) clip.File.clear();
	}
	fclose(file);
	WAV_INFO info;
	if (!WavCalcParse(clip.File.data(), clip.File.size(), info)) {
		hal::dout << "音：PCM の WAV として読めません " << path << std::endl;
		return -1;
	}
	clip.Format.wFormatTag = WAVE_FORMAT_PCM;
	clip.Format.nChannels = info.Channels;
	clip.Format.nSamplesPerSec = info.SampleRate;
	clip.Format.wBitsPerSample = info.BitsPerSample;
	clip.Format.nBlockAlign = info.BlockAlign;
	clip.Format.nAvgBytesPerSec = info.SampleRate * info.BlockAlign;
	clip.DataOffset = info.DataOffset;
	clip.DataSize = info.DataSize - info.DataSize % info.BlockAlign;
	m_Clips.push_back(std::move(clip));
	return static_cast<int>(m_Clips.size()) - 1;
}

int SoundEngine::PlayClip(int sound, float volume, float pitch, bool panned, float pan, int backgroundSlot, int intro)
{
	if (m_XAudio == nullptr || sound < 0 || sound >= static_cast<int>(m_Clips.size())) return -1;
	// 同じフレーム中に鳴り終わった音も回収する。環境音と曲は専用の枠を使い、繰り返して鳴らす。
	const bool background = backgroundSlot >= 0;
	const int use = background ? backgroundSlot : m_Slots.SelectEffect(
		[this](int i) { return IsFinished(m_Voices[i]); });
	DestroySlot(use);
	Voice& slot = m_Voices[use];
	const Clip& clip = m_Clips[sound];
	if (FAILED(m_XAudio->CreateSourceVoice(&slot.Source, &clip.Format))) {
		slot.Source = nullptr;
		return -1;
	}
	XAUDIO2_BUFFER buffer{};
	buffer.AudioBytes = static_cast<UINT32>(clip.DataSize);
	buffer.pAudioData = clip.File.data() + clip.DataOffset;
	if (background) buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
	buffer.Flags = XAUDIO2_END_OF_STREAM;
	slot.Source->SetVolume(volume);
	slot.Channels = clip.Format.nChannels;
	if (pitch > 0.0f && pitch != 1.0f) slot.Source->SetFrequencyRatio(pitch);
	if (panned) ApplyPan(slot, pan);
	// 前奏があれば先に並べ、終わると同じ声のまま繰り返しへ続ける（形式が同じ音だけ）。
	if (background && intro >= 0 && intro < static_cast<int>(m_Clips.size())) {
		const Clip& head = m_Clips[intro];
		if (memcmp(&head.Format, &clip.Format, sizeof(WAVEFORMATEX)) == 0) {
			XAUDIO2_BUFFER first{};
			first.AudioBytes = static_cast<UINT32>(head.DataSize);
			first.pAudioData = head.File.data() + head.DataOffset;
			slot.Source->SubmitSourceBuffer(&first);
		}
	}
	if (FAILED(slot.Source->SubmitSourceBuffer(&buffer)) || FAILED(slot.Source->Start(0))) {
		DestroySlot(use);
		return -1;
	}
	return m_Slots.Start(use);
}

int SoundEngine::Play(int sound, float volume, float pitch, bool panned, float pan)
{
	return PlayClip(sound, volume, pitch, panned, pan, -1, -1);
}

int SoundEngine::PlayBackground(int sound, float volume, int slot, int intro)
{
	return PlayClip(sound, volume, 1.0f, false, 0.0f, slot, intro);
}

void SoundEngine::SetMix(int voice, float volume, float pan)
{
	const int slot = m_Slots.Find(voice);
	if (slot < 0) return;
	m_Voices[slot].Source->SetVolume(volume);
	ApplyPan(m_Voices[slot], pan);
}

void SoundEngine::SetVolume(int voice, float volume)
{
	const int slot = m_Slots.Find(voice);
	if (slot >= 0) m_Voices[slot].Source->SetVolume(volume);
}

void SoundEngine::Stop(int voice)
{
	const int slot = m_Slots.Find(voice);
	if (slot >= 0) DestroySlot(slot);
}

bool SoundEngine::IsPlaying(int voice) const
{
	const int slot = m_Slots.Find(voice);
	return slot >= 0 && !IsFinished(m_Voices[slot]);
}

void SoundEngine::StopAll(void)
{
	for (int i = 0; i < SoundSlots::COUNT; ++i) DestroySlot(i);
}

void SoundEngine::SetMasterVolume(float volume)
{
	m_MasterVolume = volume;
	ApplyVolume();
}

void SoundEngine::SetMuted(bool muted)
{
	m_Muted = muted;
	ApplyVolume();
}

void SoundEngine::ApplyVolume()
{
	if (m_Master) m_Master->SetVolume(m_Muted ? 0.0f : m_MasterVolume * OUTPUT_VOLUME);
}

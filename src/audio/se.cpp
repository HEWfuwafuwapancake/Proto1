#include "audio/se.h"

#include <random>
#include <cstdio>
#include "audio/toysoundcalc.h"
#include "audio/sound.h"

namespace
{
	static constexpr int MAX_VARIANTS = 11;
	struct SE_ENTRY
	{
		SE_ID Id;
		const char* Name;
		float Volume;
		int Count;
		SE_VOLUME Genre;
	};
	static constexpr int VOLUME_STEPS = 10;
	static constexpr int VOLUME_DEFAULT_LEVEL = VOLUME_STEPS;

	// 名前と同じ WAV。2つ目からは _v2、_v3 ... を付ける。
	constexpr SE_ENTRY SE_TABLE[] = {
#define SE_ENTRY_ROW(id, volume, count, genre) { id, #id, volume, count, genre },
#include "audio/se_catalog.inc"
#undef SE_ENTRY_ROW
	};
	constexpr bool ValidTable()
	{
		for (int i = 0; i < SE_COUNT; ++i) {
			if (SE_TABLE[i].Genre != SE_VOLUME_MENU && SE_TABLE[i].Genre != SE_VOLUME_BATTLE) return false;
			if (SE_TABLE[i].Id != i || SE_TABLE[i].Count < 1 || SE_TABLE[i].Count > MAX_VARIANTS) return false;
		}
		return true;
	}
	static_assert(ValidTable(), "音の並び・区分・候補数を確認してください");
	static_assert(sizeof(SE_TABLE) / sizeof(SE_TABLE[0]) == SE_COUNT, "効果音の件数を確認してください");

	/// 読み込んだ効果音（候補ごとの音の番号と、表の音量）
	struct SE_LOADED
	{
		int Sounds[MAX_VARIANTS];
		int Preview[MAX_VARIANTS]; // 欠損時もファイル名と試聴番号をずらさない
		int Count = 0;
		float Volume = 1.0f;
	};

	SoundEngine s_Engine;
	SE_LOADED s_Loaded[SE_COUNT];
	// 候補を選ぶ乱数。ゲームの乱数（オンラインで全員そろえる）とは別にする。
	std::minstd_rand s_Random(12345u);
	SE_LISTENER s_Listeners[SE_LISTENER_MAX];
	int s_ListenerCount = 0;
	// オプションの音量の段（ジャンルごと。SeInitialize では戻さない）
	int s_VolumeLevels[SE_VOLUME_COUNT] = { VOLUME_DEFAULT_LEVEL, VOLUME_DEFAULT_LEVEL, VOLUME_DEFAULT_LEVEL, VOLUME_DEFAULT_LEVEL };

	constexpr float BATTLE_SE_SCALE = 0.80f; // 戦闘の効果音全体に掛ける倍率（曲を上げた分、重なったときの合計を増やさない）

	// ジャンルの音量の倍率（全体は XAudio2 の出口で掛けるので、ここでは掛けない）。
	float VolumeScale(SE_VOLUME genre)
	{
		return static_cast<float>(s_VolumeLevels[genre]) / VOLUME_STEPS;
	}

	float GetGenreScale(SE_ID id)
	{
		const SE_VOLUME genre = SE_TABLE[id].Genre;
		return VolumeScale(genre) * (genre == SE_VOLUME_BATTLE ? BATTLE_SE_SCALE : 1.0f);
	}

	// 候補を1つ選んで、決めた大きさ・左右で鳴らす。
	int PlayLoaded(SE_ID id, float volume, bool panned, float pan)
	{
		if (id < 0 || id >= SE_COUNT) return -1;
		const SE_LOADED& loaded = s_Loaded[id];
		if (loaded.Count == 0) return -1;
		const float scale = GetGenreScale(id);
		if (scale <= 0.0f) return -1; // 音量 0 のジャンルは鳴らさない
		const int pick = loaded.Count == 1 ? 0 : static_cast<int>(s_Random() % static_cast<unsigned>(loaded.Count));
		return s_Engine.Play(loaded.Sounds[pick], volume * scale, 1.0f, panned, pan);
	}
}

namespace
{
	constexpr const char* TITLE_SONG = "assets/sounds/bgm/M1_TitleCall.wav"; // 終わりと頭がつながる曲（繰り返して流す）
	constexpr const char* VICTORY_SONG = "assets/sounds/bgm/V1_Victory.wav"; // 結果の画面の頭で1回流す（終わるとタイトル曲の頭につながる）
	constexpr float TITLE_SONG_VOLUME = 0.40f;
	// 試合中の曲（BATTLE_SONG の順。どれも終わりと頭がつながる）。
	constexpr const char* BATTLE_SONGS[] = {
		"assets/sounds/bgm/Post1_StarExpress.wav",
		"assets/sounds/bgm/Room1_NipperFunk.wav",
		"assets/sounds/bgm/Neon1_Drift.wav",
		"assets/sounds/bgm/Colo1_SandHorn.wav",
	};
	static_assert(sizeof(BATTLE_SONGS) / sizeof(BATTLE_SONGS[0]) == BATTLE_SONG_COUNT, "試合中の曲の数");
	constexpr float BATTLE_SONG_VOLUME = 0.65f; // 攻撃の合間に曲がはっきり聞こえる大きさ（0.35 では攻撃音より10dB以上小さく、聞こえなかった）
	int s_BattleSongs[BATTLE_SONG_COUNT] = { -1, -1, -1, -1 };
	int s_BattleVoice = -1;
	int s_TitleSong = -1;
	int s_VictorySong = -1;
	int s_TitleVoice = -1;
	bool s_LogoPlayed = false; // タイトルに入ってからロゴの音を鳴らしたか
	bool s_TitleStarted = false; // メニューに入ってから曲を始めたか（読めなかったときに毎フレーム始め直さない）

	void FileName(char (&name)[96], const SE_ENTRY& entry, int variant)
	{
		if (variant == 0) sprintf_s(name, "%s.wav", entry.Name);
		else sprintf_s(name, "%s_v%d.wav", entry.Name, variant + 1);
	}
}

void SeFinalize()
{
#ifdef _DEBUG
	SeStopPreview();
#endif
	SeUpdateTitle(false, false, false);
	SeStopBattleSong();
	SeSetListeners(nullptr, 0);
	s_Engine.Finalize();
	for (auto& loaded : s_Loaded) loaded = {};
	s_TitleSong = -1;
	s_VictorySong = -1;
	for (int& song : s_BattleSongs) song = -1;
}

void SeUpdate()
{
	s_Engine.Update();
}

void SeSetMuted(bool muted)
{
	s_Engine.SetMuted(muted);
}

void SeInitialize(void)
{
	SeFinalize();
	if (!s_Engine.Initialize()) return;
	s_TitleSong = s_Engine.Load(TITLE_SONG);
	s_VictorySong = s_Engine.Load(VICTORY_SONG);
	for (int i = 0; i < BATTLE_SONG_COUNT; ++i) s_BattleSongs[i] = s_Engine.Load(BATTLE_SONGS[i]);
	for (const SE_ENTRY& entry : SE_TABLE) {
		SE_LOADED& loaded = s_Loaded[entry.Id];
		loaded.Volume = entry.Volume;
		for (int i = 0; i < entry.Count; ++i) {
			char name[96], path[160];
			FileName(name, entry, i);
			sprintf_s(path, "assets/sounds/se/Toybox/%s", name);
			const int sound = s_Engine.Load(path);
			loaded.Preview[i] = sound;
			if (sound >= 0) loaded.Sounds[loaded.Count++] = sound;
		}
	}
}

void SePlaySlider(SE_VOLUME volume)
{
	static_assert(SE_TABLE[SE_MENU_SLIDER].Count == VOLUME_STEPS + 1);
	if (volume < 0 || volume >= SE_VOLUME_COUNT) return;
	const auto& slider = s_Loaded[SE_MENU_SLIDER];
	const float scale = volume == SE_VOLUME_MASTER ? 1.0f : VolumeScale(volume);
	const int sound = slider.Preview[SeGetVolumeLevel(volume)];
	if (sound >= 0 && scale > 0.0f) s_Engine.Play(sound, slider.Volume * scale);
}

void SeUpdateTitle(bool title, bool menu, bool victory)
{
	if (title && !s_LogoPlayed) SePlay(SE_MENU_LOGO, 0.45f);
	s_LogoPlayed = title;
	if (!menu) {
		s_Engine.Stop(s_TitleVoice);
		s_TitleVoice = -1;
		s_TitleStarted = false;
		return;
	}
	if (s_TitleStarted) return;
	s_TitleStarted = true;
	s_TitleVoice = s_Engine.PlayBackground(s_TitleSong, TITLE_SONG_VOLUME * VolumeScale(SE_VOLUME_BGM), SoundSlots::MUSIC,
		victory ? s_VictorySong : -1);
}

void SePlayBattleSong(BATTLE_SONG song)
{
	SeStopBattleSong();
	if (song < 0 || song >= BATTLE_SONG_COUNT) return;
	s_BattleVoice = s_Engine.PlayBackground(s_BattleSongs[song], BATTLE_SONG_VOLUME * VolumeScale(SE_VOLUME_BGM), SoundSlots::MUSIC);
}

void SeStopBattleSong(void)
{
	s_Engine.Stop(s_BattleVoice);
	s_BattleVoice = -1;
}

void SeVoice::PlayAmbient(SE_ID id)
{
	Stop();
	if (id < 0 || id >= SE_COUNT || !s_Loaded[id].Count) return;
	m_Voice = s_Engine.PlayBackground(s_Loaded[id].Sounds[0], s_Loaded[id].Volume * GetGenreScale(id), SoundSlots::AMBIENT);
}

#ifdef _DEBUG
namespace
{
	int s_PreviewIndex = 0;
	int s_PreviewVoice = -1;
	int PreviewCount()
	{
		int count = 0;
		for (const auto& entry : SE_TABLE) count += entry.Count;
		return count;
	}
	const SE_ENTRY& PreviewEntry(int& variant)
	{
		variant = s_PreviewIndex;
		for (const auto& entry : SE_TABLE) {
			if (variant < entry.Count) return entry;
			variant -= entry.Count;
		}
		return SE_TABLE[0];
	}
}

void SeStopPreview()
{
	s_Engine.Stop(s_PreviewVoice);
	s_PreviewVoice = -1;
}

void SePreview(int offset)
{
	SeStopPreview();
	const int count = PreviewCount();
	s_PreviewIndex = (s_PreviewIndex + count + offset % count) % count;
	int variant;
	const SE_ENTRY& e = PreviewEntry(variant);
	const auto& clip = s_Loaded[e.Id];
	s_PreviewVoice = s_Engine.Play(clip.Preview[variant], GetGenreScale(e.Id) * e.Volume);
}

const char* SePreviewLabel()
{
	static char label[128];
	char name[96];
	int variant;
	const SE_ENTRY& e = PreviewEntry(variant);
	FileName(name, e, variant);
	sprintf_s(label, "%d/%d  %s", s_PreviewIndex + 1, PreviewCount(), name);
	return label;
}
#endif

int SeGetVolumeLevel(SE_VOLUME volume)
{
	if (volume < 0 || volume >= SE_VOLUME_COUNT) return 0;
	return s_VolumeLevels[volume];
}

int SeGetVolumeLevelCount(void)
{
	return VOLUME_STEPS + 1;
}

int SeGetVolumeDefaultLevel(void)
{
	return VOLUME_DEFAULT_LEVEL;
}

void SeSetVolumeLevel(SE_VOLUME volume, int level)
{
	if (volume < 0 || volume >= SE_VOLUME_COUNT) return;
	if (level < 0) level = 0;
	if (level > VOLUME_STEPS) level = VOLUME_STEPS;
	s_VolumeLevels[volume] = level;
	// 全体は出口の音量なので、鳴っている音にもすぐ効く。
	if (volume == SE_VOLUME_MASTER) s_Engine.SetMasterVolume(static_cast<float>(level) / VOLUME_STEPS);
	// メニューで流れている曲も、サウンドの画面で変えたらすぐ変わるようにする。
	if (volume == SE_VOLUME_BGM) s_Engine.SetVolume(s_TitleVoice, TITLE_SONG_VOLUME * VolumeScale(SE_VOLUME_BGM));
}

int SeGetVolumePercent(SE_VOLUME volume)
{
	return SeGetVolumeLevel(volume) * 100 / VOLUME_STEPS;
}

int SePlay(SE_ID id, float volume)
{
	if (id < 0 || id >= SE_COUNT) return -1;
	return PlayLoaded(id, s_Loaded[id].Volume * volume, false, 0.0f);
}

void SeSetListeners(const SE_LISTENER* listeners, int count)
{
	s_ListenerCount = 0;
	for (int i = 0; listeners != nullptr && i < count && i < SE_LISTENER_MAX; ++i) s_Listeners[s_ListenerCount++] = listeners[i];
}

bool SeIsListener(int slot)
{
	for (int i = 0; i < s_ListenerCount; ++i) {
		if (s_Listeners[i].Slot == slot) return true;
	}
	return false;
}

int SePlayAt(SE_ID id, const VEC3& position, int slotA, int slotB, float volume)
{
	if (id < 0 || id >= SE_COUNT) return -1;
	// 聞き手がいない（試合の外）ときは、場所を使わずに鳴らす。
	if (s_ListenerCount == 0) return SePlay(id, volume);
	const SE_MIX mix = SeSpatialCalcMix(s_Listeners, s_ListenerCount, position, slotA, slotB);
	return PlayLoaded(id, s_Loaded[id].Volume * volume * mix.Volume, true, mix.Pan);
}

void SeVoice::Play(SE_ID id, float volume)
{
	Stop();
	m_Spatial = false;
	m_Voice = SePlay(id, volume);
}

void SeVoice::Keep(SE_ID id, float volume)
{
	if (IsPlaying()) return;
	m_Spatial = false;
	m_Voice = SePlay(id, volume);
}

void SeVoice::PlayAt(SE_ID id, const VEC3& position, int slotA, float volume)
{
	Stop();
	if (id < 0 || id >= SE_COUNT) return;
	m_Spatial = true;
	m_Volume = s_Loaded[id].Volume * volume * GetGenreScale(id);
	m_SlotA = slotA;
	m_Voice = SePlayAt(id, position, slotA, -1, volume);
}

void SeVoice::KeepAt(SE_ID id, const VEC3& position, int slotA, float volume)
{
	if (IsPlaying()) MoveTo(position);
	else PlayAt(id, position, slotA, volume);
}

void SeVoice::MoveTo(const VEC3& position)
{
	if (!m_Spatial || s_ListenerCount == 0 || !IsPlaying()) return;
	const SE_MIX mix = SeSpatialCalcMix(s_Listeners, s_ListenerCount, position, m_SlotA, -1);
	s_Engine.SetMix(m_Voice, m_Volume * mix.Volume, mix.Pan);
}

void SeVoice::Stop(void)
{
	s_Engine.Stop(m_Voice);
	m_Voice = -1;
	m_Spatial = false;
}

bool SeVoice::IsPlaying(void) const
{
	return s_Engine.IsPlaying(m_Voice);
}

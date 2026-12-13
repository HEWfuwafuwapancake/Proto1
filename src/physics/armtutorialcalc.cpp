#include "physics/armtutorialcalc.h"

#include <cmath>
#include <cstdlib>
#include <sstream>

namespace
{
	// 「名前 値」の値を整数として読む（数でなければ false）。
	bool ReadInt(const std::string& value, int& out)
	{
		if (value.empty()) return false;
		char* end = nullptr;
		const long number = std::strtol(value.c_str(), &end, 10);
		if (end == value.c_str() || *end != '\0') return false;
		out = static_cast<int>(number);
		return true;
	}

	// 区間の中で、押す・離すのコマの並びが正しいか。
	bool IsValidSection(int frames, int press, int release)
	{
		return frames > 0 && press >= 0 && press < release && release <= frames;
	}
}

bool ArmTutorialCalcParseClip(const std::string& text, ARM_TUTORIAL_CLIP& clip)
{
	struct ENTRY { const char* Name; int ARM_TUTORIAL_CLIP::* Member; };
	static constexpr ENTRY ENTRIES[] = {
		{ "frame_width", &ARM_TUTORIAL_CLIP::FrameWidth }, { "frame_height", &ARM_TUTORIAL_CLIP::FrameHeight },
		{ "columns", &ARM_TUTORIAL_CLIP::Columns }, { "fps", &ARM_TUTORIAL_CLIP::Fps },
		{ "tap_frames", &ARM_TUTORIAL_CLIP::TapFrames }, { "tap_press", &ARM_TUTORIAL_CLIP::TapPress },
		{ "tap_release", &ARM_TUTORIAL_CLIP::TapRelease }, { "hold_frames", &ARM_TUTORIAL_CLIP::HoldFrames },
		{ "hold_press", &ARM_TUTORIAL_CLIP::HoldPress }, { "hold_release", &ARM_TUTORIAL_CLIP::HoldRelease },
	};
	static constexpr int ENTRY_COUNT = sizeof(ENTRIES) / sizeof(ENTRIES[0]);
	ARM_TUTORIAL_CLIP read;
	bool found[ENTRY_COUNT] = {};
	std::istringstream lines(text);
	std::string line;
	while (std::getline(lines, line)) {
		const size_t comment = line.find('#');
		if (comment != std::string::npos) line.erase(comment);
		std::istringstream words(line);
		std::string name, value, extra;
		if (!(words >> name)) continue;
		if (!(words >> value) || (words >> extra)) return false;
		bool known = false;
		for (int i = 0; i < ENTRY_COUNT; ++i) {
			if (name != ENTRIES[i].Name) continue;
			if (!ReadInt(value, read.*ENTRIES[i].Member)) return false;
			found[i] = known = true;
		}
		if (!known) return false;
	}
	for (bool f : found) {
		if (!f) return false;
	}
	if (read.FrameWidth <= 0 || read.FrameHeight <= 0 || read.Columns <= 0 || read.Fps <= 0) return false;
	if (!IsValidSection(read.TapFrames, read.TapPress, read.TapRelease)) return false;
	if (!IsValidSection(read.HoldFrames, read.HoldPress, read.HoldRelease)) return false;
	clip = read;
	return true;
}

void ArmTutorialPlayer::Start(const ARM_TUTORIAL_CLIP& clip, float waitSeconds)
{
	m_Clip = clip;
	m_Phase = waitSeconds > 0.0f ? ARM_TUTORIAL_PHASE_WAIT : ARM_TUTORIAL_PHASE_TAP;
	m_Time = m_Phase == ARM_TUTORIAL_PHASE_WAIT ? -waitSeconds : 0.0f;
	m_Shown = 0.0f;
}

void ArmTutorialPlayer::Stop()
{
	m_Phase = ARM_TUTORIAL_PHASE_NONE;
	m_Time = 0.0f;
	m_Shown = 0.0f;
}

void ArmTutorialPlayer::Step(float dt)
{
	if (m_Phase == ARM_TUTORIAL_PHASE_NONE || dt <= 0.0f) return;
	m_Time += dt;
	// 段階の終わりを越えた分は、次の段階へ持ち越す（1フレームが長くても全体の長さは変わらない）。
	if (m_Phase == ARM_TUTORIAL_PHASE_WAIT) {
		if (m_Time < 0.0f) return;
		m_Phase = ARM_TUTORIAL_PHASE_TAP;
		m_Shown = m_Time; // 待ちを越えた分だけ見せ始めている
	}
	else m_Shown += dt;
	const float fps = static_cast<float>(m_Clip.Fps);
	if (m_Phase == ARM_TUTORIAL_PHASE_TAP && m_Time >= m_Clip.TapFrames / fps) {
		m_Time -= m_Clip.TapFrames / fps;
		m_Phase = ARM_TUTORIAL_PHASE_HOLD;
	}
	if (m_Phase == ARM_TUTORIAL_PHASE_HOLD && m_Time >= m_Clip.HoldFrames / fps) {
		m_Time -= m_Clip.HoldFrames / fps;
		m_Phase = ARM_TUTORIAL_PHASE_FADE;
	}
	if (m_Phase == ARM_TUTORIAL_PHASE_FADE && m_Time >= FADE_SECONDS) Stop();
}

ARM_TUTORIAL_VIEW ArmTutorialPlayer::GetView() const
{
	ARM_TUTORIAL_VIEW view;
	if (m_Phase == ARM_TUTORIAL_PHASE_NONE || m_Phase == ARM_TUTORIAL_PHASE_WAIT) return view;
	view.Visible = true;
	view.Reveal = fminf(1.0f, m_Shown / REVEAL_SECONDS);
	view.Alpha = 1.0f;
	const float fps = static_cast<float>(m_Clip.Fps);
	if (m_Phase == ARM_TUTORIAL_PHASE_TAP) {
		const int frame = static_cast<int>(floorf(m_Time * fps));
		view.SheetFrame = frame < m_Clip.TapFrames ? frame : m_Clip.TapFrames - 1;
		view.Pressed = view.SheetFrame >= m_Clip.TapPress && view.SheetFrame < m_Clip.TapRelease;
		return view;
	}
	view.Hold = true;
	int frame = m_Clip.HoldFrames - 1; // 消している間は最後のコマのまま
	if (m_Phase == ARM_TUTORIAL_PHASE_HOLD) {
		frame = static_cast<int>(floorf(m_Time * fps));
		if (frame >= m_Clip.HoldFrames) frame = m_Clip.HoldFrames - 1;
	}
	else view.Alpha = fmaxf(0.0f, 1.0f - m_Time / FADE_SECONDS);
	view.SheetFrame = m_Clip.TapFrames + frame;
	view.Pressed = m_Phase == ARM_TUTORIAL_PHASE_HOLD && frame >= m_Clip.HoldPress && frame < m_Clip.HoldRelease;
	if (frame >= m_Clip.HoldRelease) view.HoldCharge = 1.0f;
	else if (frame >= m_Clip.HoldPress) {
		// ためのゲージは、押している間の時間で 0 → 1 にする（コマの区切りでなく時間でなめらかに増やす）。
		const float pressed = m_Time - m_Clip.HoldPress / fps;
		view.HoldCharge = fminf(1.0f, fmaxf(0.0f, pressed / ((m_Clip.HoldRelease - m_Clip.HoldPress) / fps)));
	}
	if (m_Phase == ARM_TUTORIAL_PHASE_FADE) view.HoldCharge = 0.0f;
	return view;
}

void ArmTutorialRule::Reset()
{
	for (int i = 0; i < TYPE_MAX; ++i) {
		m_Starts[i] = 0;
		m_Pressed[i] = false;
	}
}

bool ArmTutorialRule::CanStart(int type, bool exempt, int remainingSeconds, bool late, int lateLimit) const
{
	if (type < 0 || type >= TYPE_MAX) return false;
	if (remainingSeconds <= CUTOFF_SECONDS) return false;
	if (m_Pressed[type]) return false;
	if (late && !exempt && m_Starts[type] >= lateLimit) return false;
	return true;
}

void ArmTutorialRule::RecordStart(int type)
{
	if (type >= 0 && type < TYPE_MAX) ++m_Starts[type];
}

void ArmTutorialRule::RecordPressed(int type)
{
	if (type >= 0 && type < TYPE_MAX) m_Pressed[type] = true;
}

int ArmTutorialRule::GetStartCount(int type) const
{
	return type >= 0 && type < TYPE_MAX ? m_Starts[type] : 0;
}

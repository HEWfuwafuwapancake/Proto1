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

	// 区間のコマ数と、押す・離すのコマの並びが正しいか（押す < 離す ≦ 次に押す、離すのは区間の中）。
	bool IsValidSection(const ARM_TUTORIAL_SECTION& section)
	{
		if (section.Frames <= 0 || section.PressCount <= 0) return false;
		for (int i = 0; i < section.PressCount; ++i) {
			if (section.Press[i] < 0 || section.Press[i] >= section.Release[i] || section.Release[i] > section.Frames) return false;
			if (i + 1 < section.PressCount && section.Release[i] > section.Press[i + 1]) return false;
		}
		return true;
	}

	// 区間を流す回数（書いていなければ 1）。
	int GetRepeat(const ARM_TUTORIAL_SECTION& section)
	{
		return section.Repeat > 0 ? section.Repeat : 1;
	}

	// くり返しも塗りつぶしも含めた、区間全体のコマ数。
	int GetTotalFrames(const ARM_TUTORIAL_SECTION& section, int separatorFrames)
	{
		const int repeat = GetRepeat(section);
		return repeat * section.Frames + (repeat - 1) * separatorFrames;
	}

	// そのコマでボタンを押しているか。
	bool IsPressed(const ARM_TUTORIAL_SECTION& section, int frame)
	{
		for (int i = 0; i < section.PressCount; ++i) {
			if (frame >= section.Press[i] && frame < section.Release[i]) return true;
		}
		return false;
	}
}

bool ArmTutorialCalcParseClip(const std::string& text, ARM_TUTORIAL_CLIP& clip)
{
	ARM_TUTORIAL_CLIP read;
	struct NUMBER { const char* Name; int* Value; bool Found; };
	NUMBER numbers[] = {
		{ "frame_width", &read.FrameWidth, false }, { "frame_height", &read.FrameHeight, false },
		{ "columns", &read.Columns, false }, { "fps", &read.Fps, false },
		{ "tap_frames", &read.Tap.Frames, false }, { "hold_frames", &read.Hold.Frames, false },
		{ "tap_repeat", &read.Tap.Repeat, false }, { "hold_repeat", &read.Hold.Repeat, false },
	};
	static constexpr int REQUIRED_NUMBERS = 6; // 前から6つは必ず書く（回数は書かなくてよい）
	struct LIST { const char* Name; int* Values; int Count; };
	LIST lists[] = {
		{ "tap_press", read.Tap.Press, 0 }, { "tap_release", read.Tap.Release, 0 },
		{ "hold_press", read.Hold.Press, 0 }, { "hold_release", read.Hold.Release, 0 },
	};
	std::istringstream lines(text);
	std::string line;
	while (std::getline(lines, line)) {
		const size_t comment = line.find('#');
		if (comment != std::string::npos) line.erase(comment);
		std::istringstream words(line);
		std::string name, value;
		if (!(words >> name)) continue;
		bool known = false;
		for (NUMBER& number : numbers) {
			if (name != number.Name) continue;
			std::string extra;
			if (!(words >> value) || (words >> extra) || !ReadInt(value, *number.Value)) return false;
			number.Found = known = true;
		}
		for (LIST& list : lists) {
			if (name != list.Name) continue;
			list.Count = 0;
			while (words >> value) {
				if (list.Count >= ARM_TUTORIAL_PRESS_MAX || !ReadInt(value, list.Values[list.Count])) return false;
				++list.Count;
			}
			known = true;
		}
		if (!known) return false;
	}
	for (int i = 0; i < REQUIRED_NUMBERS; ++i) {
		if (!numbers[i].Found) return false;
	}
	if (read.Tap.Repeat < 0 || read.Tap.Repeat > ARM_TUTORIAL_REPEAT_MAX || read.Hold.Repeat < 0 || read.Hold.Repeat > ARM_TUTORIAL_REPEAT_MAX) return false;
	// 押す・離すの数は区間ごとにそろえる。
	if (lists[0].Count != lists[1].Count || lists[2].Count != lists[3].Count) return false;
	read.Tap.PressCount = lists[0].Count;
	read.Hold.PressCount = lists[2].Count;
	if (read.FrameWidth <= 0 || read.FrameHeight <= 0 || read.Columns <= 0 || read.Fps <= 0) return false;
	if (!IsValidSection(read.Tap) || !IsValidSection(read.Hold)) return false;
	clip = read;
	return true;
}

int ArmTutorialCalcRepeatCount(int frames, int fps, int separatorFrames, float minSeconds)
{
	if (frames <= 0 || fps <= 0) return 1;
	int repeat = 1;
	while (repeat < ARM_TUTORIAL_REPEAT_MAX && (repeat * frames + (repeat - 1) * separatorFrames) < minSeconds * fps) ++repeat;
	return repeat;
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
	const float tapSeconds = GetTapLead() + GetTotalFrames(m_Clip.Tap, m_Clip.SeparatorFrames) / fps;
	const float holdSeconds = GetHoldLead() + GetTotalFrames(m_Clip.Hold, m_Clip.SeparatorFrames) / fps;
	if (m_Phase == ARM_TUTORIAL_PHASE_TAP && m_Time >= tapSeconds) {
		m_Time -= tapSeconds;
		m_Phase = ARM_TUTORIAL_PHASE_HOLD;
	}
	if (m_Phase == ARM_TUTORIAL_PHASE_HOLD && m_Time >= holdSeconds) {
		m_Time -= holdSeconds;
		m_Phase = ARM_TUTORIAL_PHASE_FADE;
	}
	if (m_Phase == ARM_TUTORIAL_PHASE_FADE && m_Time >= FADE_SECONDS) Stop();
}

float ArmTutorialPlayer::GetTapLead() const
{
	return m_Clip.WaitForReveal ? REVEAL_SECONDS : 0.0f;
}

float ArmTutorialPlayer::GetHoldLead() const
{
	if (m_Clip.SwitchFrames <= 0) return 0.0f;
	// 塗りつぶし（SwitchFrames コマ。はじめに下から上書き）→ 長押しの1コマ目を下から上書き → 1コマ目で止める
	return (m_Clip.SwitchFrames + m_Clip.HoldStillFrames) / static_cast<float>(m_Clip.Fps) + SWITCH_WIPE_SECONDS;
}

ARM_TUTORIAL_VIEW ArmTutorialPlayer::GetView() const
{
	ARM_TUTORIAL_VIEW view;
	if (m_Phase == ARM_TUTORIAL_PHASE_NONE || m_Phase == ARM_TUTORIAL_PHASE_WAIT) return view;
	view.Visible = true;
	view.Reveal = fminf(1.0f, m_Shown / REVEAL_SECONDS);
	view.Alpha = 1.0f;
	view.Hold = m_Phase != ARM_TUTORIAL_PHASE_TAP;
	const ARM_TUTORIAL_SECTION& section = view.Hold ? m_Clip.Hold : m_Clip.Tap;
	const int sheetStart = view.Hold ? m_Clip.Tap.Frames : 0;
	if (m_Phase == ARM_TUTORIAL_PHASE_FADE) {
		// 消している間は最後のコマのまま
		view.SheetFrame = sheetStart + section.Frames - 1;
		view.Alpha = fmaxf(0.0f, 1.0f - m_Time / FADE_SECONDS);
		return view;
	}
	const float fps = static_cast<float>(m_Clip.Fps);
	float time = m_Time;
	if (!view.Hold) {
		// 出始めのマスクが開ききるまでは、1コマ目で止める。
		time -= GetTapLead();
		if (time < 0.0f) {
			view.SheetFrame = 0;
			return view;
		}
	}
	else if (m_Clip.SwitchFrames > 0) {
		// 単押し → 長押しの切り替え（塗りつぶしが下から上書き → 長押しの1コマ目が下から上書き → 止める）
		const float fill = m_Clip.SwitchFrames / fps;
		if (time < fill) {
			view.Separator = time >= SWITCH_WIPE_SECONDS;
			view.SheetFrame = m_Clip.Tap.Frames - 1; // 上書きされる単押しの最後のコマ
			if (!view.Separator) {
				view.Wipe = time / SWITCH_WIPE_SECONDS;
				view.WipeSeparator = true;
			}
			return view;
		}
		if (time < fill + SWITCH_WIPE_SECONDS) {
			view.Separator = true;
			view.Wipe = (time - fill) / SWITCH_WIPE_SECONDS;
			view.WipeSheetFrame = sheetStart;
			return view;
		}
		time -= GetHoldLead();
		if (time < 0.0f) {
			view.SheetFrame = sheetStart;
			return view;
		}
	}
	// くり返しの何回目の、何コマ目か（1回分は区間のコマ＋あいだの塗りつぶし）。
	const int total = GetTotalFrames(section, m_Clip.SeparatorFrames);
	int frame = static_cast<int>(floorf(time * fps));
	if (frame >= total) frame = total - 1;
	const int loopFrames = section.Frames + m_Clip.SeparatorFrames;
	const int loop = frame / loopFrames;
	const int inLoop = frame % loopFrames;
	if (inLoop >= section.Frames) {
		view.Separator = true;
		view.SheetFrame = sheetStart + section.Frames - 1;
		return view;
	}
	view.SheetFrame = sheetStart + inLoop;
	view.Pressed = IsPressed(section, inLoop);
	// ためのゲージは、1回目に押している間の時間で 0 → 1 にする（コマの区切りでなく時間でなめらかに増やす）。離したあとは満タンのまま。
	if (view.Hold) {
		const float inTime = time - loop * loopFrames / fps;
		const float press = section.Press[0] / fps, release = section.Release[0] / fps;
		view.HoldCharge = fminf(1.0f, fmaxf(0.0f, (inTime - press) / (release - press)));
	}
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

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
	const float tapSeconds = GetTapLead() + GetSectionSeconds(m_Clip.Tap);
	const float holdSeconds = GetHoldLead() + GetSectionSeconds(m_Clip.Hold);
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

float ArmTutorialPlayer::GetSwitchSeconds() const
{
	if (m_Clip.SwitchFrames <= 0 || m_Clip.Fps <= 0) return 0.0f;
	// 塗りつぶし（SwitchFrames コマ。はじめに上書き）→ 次の1コマ目を上書き → 1コマ目で止める
	return (m_Clip.SwitchFrames + m_Clip.HoldStillFrames) / static_cast<float>(m_Clip.Fps) + SWITCH_WIPE_SECONDS;
}

float ArmTutorialPlayer::GetHoldLead() const
{
	return GetSwitchSeconds();
}

float ArmTutorialPlayer::GetGapSeconds() const
{
	if (m_Clip.RepeatLikeSwitch && m_Clip.SwitchFrames > 0) {
		// 黒くしないときは、最後のコマと1コマ目で HoldStillFrames コマずつ止めるだけ
		return m_Clip.SwitchFill ? GetSwitchSeconds() : 2.0f * m_Clip.HoldStillFrames / static_cast<float>(m_Clip.Fps);
	}
	return m_Clip.SeparatorFrames / static_cast<float>(m_Clip.Fps);
}

float ArmTutorialPlayer::GetSectionSeconds(const ARM_TUTORIAL_SECTION& section) const
{
	const int repeat = GetRepeat(section);
	return repeat * section.Frames / static_cast<float>(m_Clip.Fps) + (repeat - 1) * GetGapSeconds();
}

void ArmTutorialPlayer::SetSwitchView(ARM_TUTORIAL_VIEW& view, float time, int fromFrame, int toFrame, bool fromTop) const
{
	// 塗りつぶしが fromFrame の上へ上書き → 塗りつぶし → toFrame の1コマ目が上書き → toFrame で止める
	const float fill = m_Clip.SwitchFrames / static_cast<float>(m_Clip.Fps);
	if (!m_Clip.SwitchFill) {
		// 黒くしないとき：同じ長さ（塗りつぶし＋上書き）で fromFrame → toFrame へクロスフェード → toFrame で止める
		const float fade = fill + SWITCH_WIPE_SECONDS;
		view.SheetFrame = time < fade ? fromFrame : toFrame;
		if (time < fade) {
			view.Blend = time / fade;
			view.BlendSheetFrame = toFrame;
		}
		return;
	}
	view.WipeFromTop = fromTop;
	if (time < fill) {
		view.Separator = time >= SWITCH_WIPE_SECONDS;
		view.SheetFrame = fromFrame;
		if (!view.Separator) {
			view.Wipe = time / SWITCH_WIPE_SECONDS;
			view.WipeSeparator = true;
		}
		return;
	}
	if (time < fill + SWITCH_WIPE_SECONDS) {
		view.Separator = true;
		view.SheetFrame = fromFrame;
		view.Wipe = (time - fill) / SWITCH_WIPE_SECONDS;
		view.WipeSheetFrame = toFrame;
		return;
	}
	view.SheetFrame = toFrame;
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
	const int sheetLast = sheetStart + section.Frames - 1;
	if (m_Phase == ARM_TUTORIAL_PHASE_FADE) {
		// 消している間は最後のコマのまま
		view.SheetFrame = sheetLast;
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
		// 単押し → 長押しの切り替え（下から上書き）
		if (time < GetSwitchSeconds()) {
			SetSwitchView(view, time, m_Clip.Tap.Frames - 1, sheetStart, false);
			return view;
		}
		time -= GetSwitchSeconds();
	}
	// くり返しの何回目か（1回分は区間のコマ＋あいだ）。
	const float clipSeconds = section.Frames / fps;
	const float loopSeconds = clipSeconds + GetGapSeconds();
	const int repeat = GetRepeat(section);
	int loop = static_cast<int>(floorf(time / loopSeconds));
	if (loop > repeat - 1) loop = repeat - 1;
	if (loop < 0) loop = 0;
	const float inTime = time - loop * loopSeconds;
	if (inTime >= clipSeconds && loop < repeat - 1) {
		// くり返しのあいだ（単押しは上から、長押しは下から上書き。切り替えの見せ方にしないときは塗りつぶしだけ）
		if (m_Clip.RepeatLikeSwitch && m_Clip.SwitchFrames > 0 && !m_Clip.SwitchFill) {
			// 黒くしないとき：最後のコマで止める → 1コマ目で止める
			view.SheetFrame = inTime - clipSeconds < m_Clip.HoldStillFrames / fps ? sheetLast : sheetStart;
		}
		else if (m_Clip.RepeatLikeSwitch && m_Clip.SwitchFrames > 0) SetSwitchView(view, inTime - clipSeconds, sheetLast, sheetStart, !view.Hold);
		else {
			view.Separator = true;
			view.SheetFrame = sheetLast;
		}
		return view;
	}
	int frame = static_cast<int>(floorf(inTime * fps));
	if (frame >= section.Frames) frame = section.Frames - 1;
	view.SheetFrame = sheetStart + frame;
	view.Pressed = IsPressed(section, frame);
	// ためのゲージは、1回目に押している間の時間で 0 → 1 にする（コマの区切りでなく時間でなめらかに増やす）。離したあとは満タンのまま。
	if (view.Hold) {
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

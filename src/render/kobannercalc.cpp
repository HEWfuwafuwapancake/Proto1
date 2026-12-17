#include "render/kobannercalc.h"

void KoNoticeCalc::Add(int killer, int victim)
{
	// 古いものを1つずつ後ろへずらし、あふれたいちばん古いものは捨てる。
	const int kept = m_Count < KO_NOTICE_MAX ? m_Count : KO_NOTICE_MAX - 1;
	for (int i = kept; i > 0; --i) m_Notices[i] = m_Notices[i - 1];
	m_Notices[0] = { killer, victim, 0.0f };
	m_Count = kept + 1;
}

void KoNoticeCalc::Update(float dt, float lifeSeconds)
{
	int kept = 0;
	for (int i = 0; i < m_Count; ++i) {
		KO_NOTICE notice = m_Notices[i];
		notice.Age += dt;
		if (notice.Age < lifeSeconds) m_Notices[kept++] = notice;
	}
	m_Count = kept;
}

float KoBannerCalcLife(const KO_BANNER_PARAMS& params)
{
	return params.PopSeconds + params.HoldSeconds + params.FlySeconds;
}

KO_BANNER_POSE KoBannerCalcPose(float age, const KO_BANNER_PARAMS& params)
{
	if (age < 0.0f) age = 0.0f;
	// 1. 大きく出て、ふつうの大きさへ急に縮む（終わりほどゆっくり）。
	if (age < params.PopSeconds) {
		const float t = age / params.PopSeconds;
		const float ease = 1.0f - (1.0f - t) * (1.0f - t);
		return { params.PopScale + (1.0f - params.PopScale) * ease, 0.0f, 1.0f };
	}
	age -= params.PopSeconds;
	// 2. 真ん中で止まって見せる。
	if (age < params.HoldSeconds) return { 1.0f, 0.0f, 1.0f };
	age -= params.HoldSeconds;
	// 3. 左上の KO 数へ、小さくなりながら飛んでいき、着くころに消える（始めはゆっくり）。
	if (age < params.FlySeconds) {
		const float t = age / params.FlySeconds;
		const float fly = t * t;
		return { 1.0f + (params.FlyEndScale - 1.0f) * fly, fly, 1.0f - fly };
	}
	return { params.FlyEndScale, 1.0f, 0.0f };
}

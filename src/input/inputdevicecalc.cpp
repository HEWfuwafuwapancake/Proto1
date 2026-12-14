#include "input/inputdevicecalc.h"

void InputDeviceCalc::Reset(int device)
{
	m_Device = device;
	m_Candidate = -1;
	m_CandidateSeconds = 0.0f;
	m_Elapsed = 0.0f;
}

void InputDeviceCalc::Step(float dt, int activeDevice)
{
	if (dt <= 0.0f) return;
	m_Elapsed += dt;
	if (activeDevice < 0) return; // 何も押していない間は、たまった分をそのまま残す
	if (activeDevice == m_Device) {
		m_Candidate = -1;
		m_CandidateSeconds = 0.0f;
		return;
	}
	if (activeDevice != m_Candidate) {
		m_Candidate = activeDevice;
		m_CandidateSeconds = 0.0f;
	}
	m_CandidateSeconds += dt;
	if (m_Elapsed >= LOCK_SECONDS && m_CandidateSeconds >= SWITCH_SECONDS) {
		m_Device = m_Candidate;
		m_Candidate = -1;
		m_CandidateSeconds = 0.0f;
	}
}

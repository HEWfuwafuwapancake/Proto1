#include "game/toyeffect.h"
#include "game/fightermanager.h"
#include "core/gametime.h"

void ToyEffectManager::Initialize()
{
	m_Renderer.Initialize();
	Reset();
}

void ToyEffectManager::Reset()
{
	m_Bursts.fill({});
}

void ToyEffectManager::Finalize()
{
	m_Renderer.Finalize();
}

void ToyEffectManager::Spawn(TOY_KIND kind, const VEC3& position, const PARTICLE_COLOR& color, int follow)
{
	TOY_BURST* slot = &m_Bursts[0];
	for (auto& burst : m_Bursts) {
		// 連続得点は同じ人の星を重ねず、もう一度弾ませる。
		if (kind == TOY_SCORE && burst.Kind == TOY_SCORE && follow >= 0 && burst.Follow == follow) {
			slot = &burst;
			break;
		}
		if (burst.Kind == TOY_COUNT || (slot->Kind != TOY_COUNT && burst.Age > slot->Age)) slot = &burst;
	}
	*slot = { kind, position, color, follow, 0.0f, position };
}

void ToyEffectManager::Update(const FighterManager& fighters)
{
	const float dt = GameTimeGetDeltaTime();
	for (auto& burst : m_Bursts) {
		if (burst.Kind == TOY_COUNT) continue;
		burst.Age += dt;
		if (burst.Age >= ToyCalcLife(burst.Kind) || (burst.Follow >= 0 && !fighters.IsActive(burst.Follow))) {
			burst = {};
			continue;
		}
		if (burst.Kind == TOY_PICKUP && burst.Follow >= 0) {
			const float t = burst.Age / ToyCalcLife(TOY_PICKUP);
			const VEC3 target = fighters.GetBodyPoint(burst.Follow, 0.55f);
			burst.Position = Vec3Add(burst.Origin, Vec3Scale(Vec3Sub(target, burst.Origin), t * t));
		}
		else if (burst.Follow >= 0) burst.Position = fighters.GetBodyPoint(burst.Follow, 1.25f);
	}
}

void ToyEffectManager::Draw(const ParticleCalc& particles) const
{
	m_Renderer.Draw(m_Bursts, particles);
}

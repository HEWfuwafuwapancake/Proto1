#include "render/rigcalc.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
// 残りの長さを確かめながら、先頭から順に取り出す。
class Reader
{
public:
	explicit Reader(const std::vector<unsigned char>& bytes) : m_Bytes(bytes) {}
	bool Take(void* out, size_t size)
	{
		if (size > m_Bytes.size() - m_At) return false;
		if (size > 0) std::memcpy(out, m_Bytes.data() + m_At, size);
		m_At += size;
		return true;
	}
	bool Has(size_t count, size_t size) const { return count <= (m_Bytes.size() - m_At) / size; }
	bool IsEnd() const { return m_At == m_Bytes.size(); }

private:
	const std::vector<unsigned char>& m_Bytes;
	size_t m_At = 0;
};
}

static constexpr size_t POSE_BYTES = sizeof(float) * 10; // 移動3・回転4・拡大3
static_assert(sizeof(ANIM_TRANSFORM) == POSE_BYTES, "ファイルの姿勢の並びと同じにする");
static_assert(sizeof(RIG_VERTEX) == 52, "ファイルの頂点の並びと同じにする");

static bool Read(Reader& reader, RIG_DATA& rig)
{
	char magic[4];
	unsigned counts[4]; // 部品・頂点・番号・クリップ
	if (!reader.Take(magic, sizeof(magic)) || std::memcmp(magic, "RIG1", 4) != 0 || !reader.Take(counts, sizeof(counts))) return false;
	if (counts[0] == 0 || !reader.Has(counts[0], 32 + sizeof(int) + POSE_BYTES)) return false;
	rig.Nodes.resize(counts[0]);
	for (size_t i = 0; i < rig.Nodes.size(); ++i) {
		RIG_NODE& node = rig.Nodes[i];
		char name[33]{};
		if (!reader.Take(name, 32) || !reader.Take(&node.Parent, sizeof(int)) || !reader.Take(&node.BindPose, POSE_BYTES)) return false;
		if (node.Parent >= static_cast<int>(i)) return false;
		node.Name = name;
	}
	if (!reader.Has(counts[1], sizeof(RIG_VERTEX))) return false;
	rig.Vertices.resize(counts[1]);
	if (!reader.Take(rig.Vertices.data(), sizeof(RIG_VERTEX) * rig.Vertices.size()) || !reader.Has(counts[2], sizeof(unsigned))) return false;
	rig.Indices.resize(counts[2]);
	if (!reader.Take(rig.Indices.data(), sizeof(unsigned) * rig.Indices.size())) return false;
	for (const RIG_VERTEX& vertex : rig.Vertices) if (vertex.Node >= rig.Nodes.size()) return false;
	for (unsigned index : rig.Indices) if (index >= rig.Vertices.size()) return false;
	for (unsigned i = 0; i < counts[3]; ++i) {
		RIG_CLIP clip;
		char name[17]{};
		unsigned frames = 0;
		if (!reader.Take(name, 16) || !reader.Take(&frames, sizeof(frames)) || !reader.Take(&clip.FramesPerSecond, sizeof(float))) return false;
		if (frames == 0 || clip.FramesPerSecond <= 0.0f || !reader.Has(frames, POSE_BYTES * rig.Nodes.size())) return false;
		clip.Name = name;
		clip.Frames.resize(frames * rig.Nodes.size());
		reader.Take(clip.Frames.data(), POSE_BYTES * clip.Frames.size());
		rig.Clips.push_back(std::move(clip));
	}
	return reader.IsEnd();
}

bool RigCalcRead(const std::vector<unsigned char>& bytes, RIG_DATA& rig)
{
	rig = {};
	Reader reader(bytes);
	if (Read(reader, rig)) return true;
	rig = {};
	return false;
}

int RigCalcFindClip(const RIG_DATA& rig, const char* name)
{
	for (size_t i = 0; i < rig.Clips.size(); ++i) if (rig.Clips[i].Name == name) return static_cast<int>(i);
	return -1;
}

int RigCalcFindNode(const RIG_DATA& rig, const char* name)
{
	for (size_t i = 0; i < rig.Nodes.size(); ++i) if (rig.Nodes[i].Name == name) return static_cast<int>(i);
	return -1;
}

std::vector<ANIM_TRANSFORM> RigCalcSample(const RIG_DATA& rig, int clip, float seconds)
{
	const size_t count = rig.Nodes.size();
	std::vector<ANIM_TRANSFORM> pose(count);
	if (clip < 0 || static_cast<size_t>(clip) >= rig.Clips.size()) {
		for (size_t i = 0; i < count; ++i) pose[i] = rig.Nodes[i].BindPose;
		return pose;
	}
	const RIG_CLIP& source = rig.Clips[clip];
	const float last = static_cast<float>(source.Frames.size() / count - 1);
	const float frame = (std::min)((std::max)(seconds * source.FramesPerSecond, 0.0f), last);
	const size_t first = static_cast<size_t>(frame);
	const size_t next = (std::min)(first + 1, static_cast<size_t>(last));
	for (size_t i = 0; i < count; ++i) {
		pose[i] = AnimCalcBlend(source.Frames[first * count + i], source.Frames[next * count + i], frame - static_cast<float>(first));
	}
	return pose;
}

void RigCalcBlend(std::vector<ANIM_TRANSFORM>& from, const std::vector<ANIM_TRANSFORM>& to, float weight)
{
	for (size_t i = 0; i < from.size() && i < to.size(); ++i) from[i] = AnimCalcBlend(from[i], to[i], weight);
}

std::vector<ANIM_MATRIX> RigCalcGlobals(const RIG_DATA& rig, const std::vector<ANIM_TRANSFORM>& locals)
{
	std::vector<ANIM_MATRIX> globals(rig.Nodes.size());
	for (size_t i = 0; i < globals.size(); ++i) {
		const ANIM_MATRIX local = AnimCalcMatrix(locals[i]);
		const int parent = rig.Nodes[i].Parent;
		globals[i] = parent < 0 ? local : AnimCalcCompose(local, globals[parent]);
	}
	return globals;
}

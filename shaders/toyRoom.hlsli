// 郵便局（子供部屋）の光・影・模様（No.268。元はチームの作例 StarMail_Maya 1 の toyRoom.hlsli）
// shaderPixel3D.hlsl が、FogTone.w（描き方）が 0 より大きいときだけ呼ぶ。描き方の番号は src/core/shader.h の SHADER_TOY_MODE と同じ。
// 影や模様の位置は、広さの倍率 1 の郵便局の座標で書いてある（XZ を FogTone.z（広さの倍率）で割ってから使う）。

// 描き方の番号（SHADER_TOY_MODE と同じ並び）
static const int TOY_MODE_FLOOR = 1;		// 床（板張り）
static const int TOY_MODE_CENTER = 2;		// 仕分け台（布。縫い目を描く）
static const int TOY_MODE_ROOF = 3;		// 集配棟（段ボール。ラベルを描く）
static const int TOY_MODE_OTHER = 4;		// 坂など、ほかの区画
static const int TOY_MODE_WALL = 5;		// 部屋の壁・床・天井
static const int TOY_MODE_WINDOW = 6;		// 窓
static const int TOY_MODE_SET = 7;		// Maya のセット（StarMail.glb）
static const int TOY_MODE_FURNITURE = 8;	// 家具（ベッド・本棚など）

// 箱の形のやわらかい影（d：箱の中心からの位置、size：箱の半分の大きさ、spread：ぼけの広さ）
float ToyBoxShadow(float2 d, float2 size, float spread)
{
	return exp(-length(max(abs(d) - size, 0.0)) / spread);
}

// 部屋の光を当てた色を返す（c：テクスチャと頂点の色を掛けた色）
float3 ToyLighting(PS_IN input, float3 c)
{
	int mode = int(FogTone.w);
	float3 p = input.WorldPosition;
	p.xz /= FogTone.z;
	float3 n = normalize(input.WorldNormal + float3(0, 0.00001, 0));
	float3 v = normalize(FogEye.xyz - input.WorldPosition);
	float3 key = normalize(float3(-0.54, 0.78, -0.52));	// 窓から差す主な光の向き
	float facing = saturate(dot(n, key));
	float3 light = float3(0.65, 0.64, 0.68) + n.y * 0.12 + facing * float3(0.39, 0.35, 0.28);
	float3 spec = 0;
	float rim = pow(1 - saturate(dot(v, n)), 3);
	float h = saturate(dot(n, normalize(key + v)));
	float2 q = p.xz;
	float edge = max(abs(p.x), abs(p.z));
	if (mode <= TOY_MODE_OTHER)
	{
		// 地形：2つの窓から差す、午後の日だまり。
		float2 uv = float2(p.x - .34 * p.z + 3, p.z + p.y * 1.4);
		float sun = (1 - smoothstep(6, 10, abs(uv.x))) * (1 - smoothstep(10, 17, abs(uv.y + 7)));
		sun *= 0.48 + 0.52 * smoothstep(0.1, 0.95, min(abs(uv.x), abs(uv.y + 7)));
		light = light * float3(.84, .865, .91) + sun * float3(.27, .215, .14);
		if (mode == TOY_MODE_FLOOR)
		{
			// 床：集配棟（x = ±18 の箱）と仕分け台のまわりに落ちる影と、つや。
			float occlusion = ToyBoxShadow(abs(q) - float2(18, 0), float2(4, 7), 1.75);
			float cast = ToyBoxShadow(abs(q - float2(1.85, 2.4)) - float2(18, 0), float2(4, 7), 0.74);
			float pad = ToyBoxShadow(q, float2(7.8, 7.8), 0.72);
			light *= 1 - 0.33 * occlusion - 0.18 * cast - 0.25 * pad;
			spec = pow(h, 18) * .115;
		}
		if (mode == TOY_MODE_ROOF)
		{
			// 集配棟：段ボールのふちを少し明るくし、エアメールのふちと封筒の印のラベルを貼る。
			float2 box = float2(abs(abs(p.x) - 18), abs(p.z));
			float border = n.y > 0.5 ? min(4 - box.x, 7 - box.y) : min(p.y, 6 - p.y);
			c *= .94 + .08 * smoothstep(0, 0.16, border);
			float2 label = abs(n.x) > .5 ? float2(p.z - 2, p.y - 3.55) : float2(abs(p.x) - 18, p.y - 3.4);
			if (n.y > .5) label = float2(p.z + 2.2, abs(p.x) - 16.1);
			float outside = max(abs(label.x) - 1.92, abs(label.y) - 1.15);
			float3 ink = cos((label.x + label.y) * 6.4) > 0 ? float3(.88, .19, .16) : float3(.14, .34, .71);
			float3 paper = float3(1, .94, .78);
			float2 mark = abs(label / float2(1.21, .65));
			if (max(mark.x, mark.y) < 1.0 && (max(mark.x, mark.y) > .88 || abs(label.y * 1.55 - mark.x + .12) < .106))
				paper = float3(.15, .25, .43);
			c = lerp(c, outside > -.16 ? ink : paper, 1 - smoothstep(-.035, .035, outside));
			light *= .80 + .2 * smoothstep(0, 1.15, p.y);
		}
		if (mode == TOY_MODE_CENTER)
		{
			// 仕分け台：八角形のふちに沿った、破線の縫い目。
			float seam = min(8 - max(abs(p.x), abs(p.z)), (14 - abs(p.x) - abs(p.z)) * .707);
			float dash = smoothstep(-.12, .25, cos((abs(p.x) + abs(p.z)) * 14));
			if (n.y > .5) c = lerp(c, float3(1, .87, .6), .86 * dash * (1 - smoothstep(.025, .07, abs(seam - .31))));
		}
	}
	if (mode == TOY_MODE_WALL)
	{
		// 壁：上ほど明るく、部屋の隅ほど暗い。窓の間（x = 0）を少し明るく。
		light = (.78 + .2 * smoothstep(-2, 14, p.y)) * (1 - .16 * smoothstep(40, 50, min(abs(p.x), abs(p.z))));
		light += .135 * exp(-abs(p.x) / 13);
	}
	if (mode == TOY_MODE_WINDOW)
	{
		light = 1.08;
		spec = float3(.10, .084, .05);
	}
	if (mode >= TOY_MODE_SET)
	{
		// モデル：エナメルのつやとふちの光。床に近いほど・壁に近いほど暗く、反対側から弱い青い光。
		float gloss = mode == TOY_MODE_SET ? .26 : .065;
		spec = gloss * (pow(h, 46) + .25 * pow(h, 9)) + rim * float3(.115, .122, .15);
		light *= (.72 + .28 * smoothstep(-8, 1, p.y)) * (1 - .13 * smoothstep(45, 50, edge));
		light += saturate(dot(n, normalize(float3(1, .6, .5)))) * float3(.09, .125, .165);
	}
	// 遠くを少しだけ暖かいもやに寄せる。
	float haze = .072 * smoothstep(24, 95, length(input.WorldPosition - FogEye.xyz));
	return lerp(c * light + spec, float3(1, .85, .66), haze);
}

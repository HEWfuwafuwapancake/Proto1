// 最強アームの輪の中に張る、半透明の膜（1枚の板に、地・渦・縁・腕の穴・拳の模様を重ねる）
// 位置は輪のモデルの単位（膜の半径 15.7）。角度は拳の出る側（表）から見たもの。

static const float FILM_RADIUS = 15.7;
static const float FILM_TURN = 6.2831853;

// 上に色を重ねる（a は濃さ）。
float4 FilmOver(float4 under, float3 color, float alpha)
{
	float total = alpha + under.a * (1.0 - alpha);
	return float4((color * alpha + under.rgb * under.a * (1.0 - alpha)) / max(total, 0.0001), total);
}

// 8本の渦の腕。中心から外へ curl だけ巻き、外ほど太い。
float FilmSpiral(float radius, float angle, float offset, float curl, float width, float grow)
{
	float t = saturate(radius / FILM_RADIUS);
	float step = FILM_TURN / 8.0;
	float turn = angle - offset - curl * pow(t, 0.85);
	float gap = abs(turn - step * round(turn / step)) * radius;
	float half = width * pow(max(t, 0.001), grow) * (1.0 - 0.35 * pow(t, 6.0));
	return 1.0 - smoothstep(half * 0.7, half * 1.1 + 0.02, gap);
}

// 四角い枠の線
float FilmFrame(float2 p, float2 low, float2 high)
{
	float2 inside = min(p - low, high - p);
	float d = min(inside.x, inside.y);
	return smoothstep(-0.1, 0.1, d) * (1.0 - smoothstep(0.55, 0.85, d));
}

float4 PortalFilm(float2 p)
{
	float radius = length(p);
	float t = radius / FILM_RADIUS;
	bool front = RigMode.w < 1.5;
	float seconds = RigClipA.x * RigClipA.y;
	float angle = atan2(p.x, p.y);
	float3 light = float3(0.714, 0.517, 1.0);

	float4 color = float4(0.199, 0.068, 0.302, lerp(0.55, 0.75, smoothstep(0.6, 1.0, t)));
	// 奥の渦と手前の渦を、違う速さで回す。裏は中心ほど明るく、吸い込まれて見える。
	float farSpin = radians(22.5 + seconds * -55.0);
	float nearSpin = radians(seconds * -160.0);
	color = FilmOver(color, float3(0.304, 0.142, 0.497), 0.50 * FilmSpiral(radius, angle, farSpin, radians(118.0), 1.15, 1.0));
	color = FilmOver(color, float3(0.427, 0.200, 0.673), 0.64 * FilmSpiral(radius, angle, nearSpin, radians(96.0), front ? 2.05 : 1.7, front ? 1.0 : 0.55));
	color = FilmOver(color, light, (front ? 0.70 : 0.70 * (1.0 - smoothstep(0.55, 0.75, t)))
		* FilmSpiral(radius, angle, nearSpin + radians(front ? -1.5 : 1.5), radians(96.0), front ? 0.34 : 0.42, front ? 1.0 : 0.12));
	// 撃つ直前に、4本の指の甲と親指の形が浮かぶ。
	float omen = FilmFrame(p, float2(1.5, -10.5), float2(11.0, -6.6));
	for (int i = 0; i < 4; ++i)
	{
		float lift = (i == 1 || i == 2) ? 0.8 : 0.0;
		omen = max(omen, FilmFrame(p, float2(-9.7 + i * 5.05, -5.5 + lift), float2(-5.4 + i * 5.05, 7.5 + lift)));
	}
	color = FilmOver(color, light, omen * RigClipA.w);
	// 腕が通っている所は暗く閉じ、断面を見せない。
	float hole = RigClipA.z;
	if (hole > 0.0)
	{
		float inside = 1.0 - smoothstep(hole - 0.25, hole, radius);
		float swirl = FilmSpiral(radius, angle, nearSpin, radians(150.0), 0.9, 0.4);
		color = FilmOver(color, lerp(float3(0.149, 0.050, 0.247), light, swirl * 0.7), 0.97 * inside);
		color = FilmOver(color, light, 0.8 * (1.0 - smoothstep(0.15, 0.6, abs(radius - hole))));
	}
	color = FilmOver(color, front ? float3(1.0, 0.843, 0.491) : light, 0.95 * smoothstep(0.945, 0.965, t));
	color.a *= 1.0 - smoothstep(0.985, 1.0, t);
	return color;
}

# 郵便局（子供部屋）の素材

No.268 で、チームの作例「StarMail_Maya 1」から移した、郵便局の見た目の素材です。当たり判定には使いません（`src/game/stage.cpp` が描くだけ）。

| ファイル | 中身 | 出典 |
|---|---|---|
| `StarMail.glb` | ロボット・ロケット・色鉛筆・部屋の飾り（Maya のセット `StarMail_Set`） | チームの制作。元は `assets/models/source/starmail/StarMail.ma`、書き出しは `tools/maya/build_starmail.py` |
| `teddy.glb` | テディベア | Mint「Brown Teddy Bear」（CC0） https://mint.gg/free-3d-models/brown-teddy-bear |
| `vintage_day_bed/`・`throw_pillows_01/`・`wooden_bookshelf_worn/`・`SchoolDesk_01/`・`WoodenChair_01/`・`desk_lamp_arm_01/`・`alarm_clock_01/`・`rubber_duck_toy/`・`gamepad/` | ベッド・枕・本棚・机・椅子・ランプ・時計・アヒル・ゲームパッド | Poly Haven（CC0） https://polyhaven.com/models |
| `assets/textures/toyroom/` | 床・壁紙（雲）・窓の外・布・段ボール・ベルト・仕掛けの模様 | 生成素材 |

- ゲームはベースカラー（`_diff`）だけを使います。Poly Haven の法線・粗さなどの画像（`_nor_gl`・`_arm`・`_rough`）は gltf が指しているので一緒に置いてありますが、描画には使いません。

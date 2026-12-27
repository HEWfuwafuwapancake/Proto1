#pragma once
#include "core/dx11.h"

/// @brief モデル管理を初期化する（以前のバッファがあれば解放する）
void ModelInitialize(void);
/// @brief 読み込んだすべてのモデルのバッファを解放する
void ModelFinalize(void);
/// @brief 作業フォルダからの相対パスでモデル（OBJ・FBX など）を読み込み、頂点バッファを作る
/// @details .obj は自作の読み込み、それ以外（.fbx など）は Assimp で読む。FBX の材質の色のテクスチャは、
///          ファイルに埋め込まれたものか、同じフォルダの画像を貼る（テクスチャのない材質は材質の色）。
///          頂点の色を持つモデル（マップの景観の .glb など）は、材質の色に頂点の色を掛ける
/// @param path モデルのパス。OBJ は mtllib があれば同じフォルダの MTL を読み、頂点色を材質の Kd にする（MTL がなければ白）
/// @param mirrorX X について鏡写しにするかを設定する（true：鏡写しにする（片手用のモデルから反対の手用を作る）、false：そのまま）
/// @param tintMaterial ModelDrawTinted で色替えする材質の名前（nullptr なら色替えなし）。この材質の頂点色は白にする
/// @return モデル番号（同じ引数で読み込み済みなら、読み直さずに同じ番号）。ファイル・モデル・バッファ作成の失敗時は -1
int ModelLoad(const char* path, bool mirrorX = false, const char* tintMaterial = nullptr);
/// @brief モデルを原点と大きさ込みの直交する3軸で配置し、指定色で描く
/// @param model ModelLoad が返した番号（無効な番号は描かない）
/// @param origin モデルの原点を置くワールド座標
/// @param xAxis モデルの X 軸（長さが倍率）
/// @param yAxis モデルの Y 軸（長さが倍率）
/// @param zAxis モデルの Z 軸（長さが倍率）
/// @param color 色（RGBA）
void ModelDraw(int model, const XMFLOAT3& origin, const XMFLOAT3& xAxis,
	const XMFLOAT3& yAxis, const XMFLOAT3& zAxis, const XMFLOAT4& color);
/// @brief モデルを材質の色のまま描き、ModelLoad の tintMaterial の部分だけを指定色で描く（対象がないときは全体に指定色を掛ける）
/// @param model ModelLoad が返した番号（無効な番号は描かない）
/// @param origin モデルの原点を置くワールド座標
/// @param xAxis モデルの X 軸（長さが倍率）
/// @param yAxis モデルの Y 軸（長さが倍率）
/// @param zAxis モデルの Z 軸（長さが倍率）
/// @param tint 色替えする部分の色（RGBA）
void ModelDrawTinted(int model, const XMFLOAT3& origin, const XMFLOAT3& xAxis,
	const XMFLOAT3& yAxis, const XMFLOAT3& zAxis, const XMFLOAT4& tint);

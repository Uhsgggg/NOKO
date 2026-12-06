#include "SilhouetteOutlineRenderer.h"

#include "Engine/Graphics/DirectX/DirectX.h"
#include "Engine/Graphics/DirectX/Texture.h"
#include "Game/Objects/FbxObject.h"

#include <DirectXMath.h>
#include <Windows.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <climits>
#include <vector>

#pragma comment(lib, "d3dcompiler.lib")

using Microsoft::WRL::ComPtr;
using namespace DirectX;
using namespace std;

namespace
{
    // 1回のパッチで扱うモデル数の上限
    const UINT kMaxObjects = 128;

    // タイル1個の大きさ
    const UINT kTileSize = 32;

    // 輪郭線の最大半径
    const UINT kMaxOutlineRadius = 8;

    //========================================
    // 現在の描画状態を保存・復元する構造体
    //========================================
    struct SavedPipelineState
    {
        //========================================
        // コンストラクタ
        //========================================

        // 現在のDirectX11の描画設定を保存する
        explicit SavedPipelineState(
            ID3D11DeviceContext* ctx)
            : context(ctx)
        {
            // 描画先と深度バッファ
            ctx->OMGetRenderTargets(
                1,
                renderTarget.GetAddressOf(),
                depthView.GetAddressOf()
            );

            // 深度・ブレンド設定
            ctx->OMGetDepthStencilState(
                depthState.GetAddressOf(),
                &stencilRef
            );

            ctx->OMGetBlendState(
                blendState.GetAddressOf(),
                blendFactor,
                &sampleMask
            );

            // ラスタライザーとシザーテスト
            ctx->RSGetState(
                rasterState.GetAddressOf()
            );

            scissorCount =
                D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;

            ctx->RSGetScissorRects(
                &scissorCount,
                scissorRects
            );

            // 現在のシェーダー
            ctx->VSGetShader(
                vertexShader.GetAddressOf(),
                nullptr, nullptr
            );

            ctx->PSGetShader(
                pixelShader.GetAddressOf(),
                nullptr, nullptr
            );

            ctx->GSGetShader(
                geometryShader.GetAddressOf(),
                nullptr, nullptr
            );

            // 頂点・インデックスの描画設定
            ctx->IAGetInputLayout(
                inputLayout.GetAddressOf()
            );

            ctx->IAGetVertexBuffers(
                0, 1,
                vertexBuffer.GetAddressOf(),
                &stride, &offset
            );

            ctx->IAGetIndexBuffer(
                indexBuffer.GetAddressOf(),
                &indexFormat, &indexOffset
            );

            ctx->IAGetPrimitiveTopology(
                &topology
            );

            // 定数バッファ
            ctx->PSGetConstantBuffers(
                0, 1,
                pixelCB0.GetAddressOf()
            );

            ctx->VSGetConstantBuffers(
                0, 1,
                vertexCB0.GetAddressOf()
            );

            ctx->VSGetConstantBuffers(
                1, 1,
                vertexCB1.GetAddressOf()
            );

            // テクスチャの接続状態
            ctx->PSGetShaderResources(
                0, 1,
                pixelSRV0.GetAddressOf()
            );

            ctx->PSGetShaderResources(
                1, 1,
                pixelSRV1.GetAddressOf()
            );

            ctx->VSGetShaderResources(
                2, 1,
                vertexSRV2.GetAddressOf()
            );
        }

        // コピーは禁止
        SavedPipelineState(const SavedPipelineState&) = delete;
        SavedPipelineState& operator=(const SavedPipelineState&) = delete;

        //========================================
        // デストラクタ
        //========================================
        
        // 元の描画状態へ戻す
        ~SavedPipelineState()
        {
            // RTVとSRVの競合を避けるため
            // まずテクスチャの接続を解除する
            ID3D11ShaderResourceView* nullViews[2] =
            {
                nullptr, nullptr
            };

            ID3D11ShaderResourceView* nullView =
                nullptr;

            context->PSSetShaderResources(
                0, 2, nullViews
            );

            context->VSSetShaderResources(
                2, 1, &nullView
            );

            // 元の描画先に戻す
            ID3D11RenderTargetView* rtv =
                renderTarget.Get();

            context->OMSetRenderTargets(
                1, &rtv, depthView.Get()
            );

            // 深度・ブレンド設定を戻す
            context->OMSetDepthStencilState(
                depthState.Get(), stencilRef
            );

            context->OMSetBlendState(
                blendState.Get(),
                blendFactor,
                sampleMask
            );

            // ラスタライザーを戻す
            context->RSSetState(
                rasterState.Get()
            );

            if (scissorCount > 0)
            {
                context->RSSetScissorRects(
                    scissorCount,
                    scissorRects
                );
            }

            // シェーダーを戻す
            context->VSSetShader(
                vertexShader.Get(), nullptr, 0
            );

            context->PSSetShader(
                pixelShader.Get(), nullptr, 0
            );

            context->GSSetShader(
                geometryShader.Get(), nullptr, 0
            );

            // 入力アセンブラを戻す
            context->IASetInputLayout(
                inputLayout.Get()
            );

            ID3D11Buffer* vb =
                vertexBuffer.Get();

            context->IASetVertexBuffers(
                0, 1, &vb, &stride, &offset
            );

            context->IASetIndexBuffer(
                indexBuffer.Get(),
                indexFormat,
                indexOffset
            );

            context->IASetPrimitiveTopology(
                topology
            );

            // 定数バッファを戻す
            ID3D11Buffer* psCB =
                pixelCB0.Get();

            ID3D11Buffer* vsCB =
                vertexCB0.Get();

            ID3D11Buffer* vsBoneCB =
                vertexCB1.Get();

            context->PSSetConstantBuffers(
                0, 1, &psCB
            );

            context->VSSetConstantBuffers(
                0, 1, &vsCB
            );

            context->VSSetConstantBuffers(
                1, 1, &vsBoneCB
            );

            // テクスチャを戻す
            ID3D11ShaderResourceView* ps0 =
                pixelSRV0.Get();

            ID3D11ShaderResourceView* ps1 =
                pixelSRV1.Get();

            ID3D11ShaderResourceView* vs2 =
                vertexSRV2.Get();

            context->PSSetShaderResources(
                0, 1, &ps0
            );

            context->PSSetShaderResources(
                1, 1, &ps1
            );

            context->VSSetShaderResources(
                2, 1, &vs2
            );
        }

        //========================================
        // 保存した状態を保管するメンバー
        //========================================

        ID3D11DeviceContext* context = nullptr;

        ComPtr<ID3D11RenderTargetView> renderTarget;
        ComPtr<ID3D11DepthStencilView> depthView;
        
        ComPtr<ID3D11DepthStencilState> depthState;
        ComPtr<ID3D11BlendState> blendState;
        ComPtr<ID3D11RasterizerState> rasterState;
        
        ComPtr<ID3D11VertexShader> vertexShader;
        ComPtr<ID3D11PixelShader> pixelShader;
        ComPtr<ID3D11GeometryShader> geometryShader;
        
        ComPtr<ID3D11InputLayout> inputLayout;
        
        ComPtr<ID3D11Buffer> vertexBuffer;
        ComPtr<ID3D11Buffer> indexBuffer;
        
        ComPtr<ID3D11Buffer> pixelCB0;
        ComPtr<ID3D11Buffer> vertexCB0;
        ComPtr<ID3D11Buffer> vertexCB1;


        ComPtr<ID3D11ShaderResourceView> pixelSRV0;
        ComPtr<ID3D11ShaderResourceView> pixelSRV1;
        ComPtr<ID3D11ShaderResourceView> vertexSRV2;

        D3D11_RECT scissorRects[
            D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE
        ] = {};
        
        UINT scissorCount = 0;
        UINT stencilRef = 0;
        
        FLOAT blendFactor[4] = 
        {
            0, 0, 0, 0
        };

        UINT sampleMask = 0xffffffff;

        UINT stride = 0;
        UINT offset = 0;
        UINT indexOffset = 0;
        
        DXGI_FORMAT indexFormat =
            DXGI_FORMAT_UNKNOWN;
        
        D3D11_PRIMITIVE_TOPOLOGY topology =
            D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    };

    //========================================
    // モデル1体のIDをGPUへ送る情報
    //========================================
    struct alignas(16) MaskObjectInfo
    {
        XMFLOAT4 info;
    };

    //========================================
    // 画面の横幅・縦幅の逆数
    //========================================
    struct alignas(16) ScreenInfo
    {
        float invWidth;
        float invHeight;
        float pad0;
        float pad1;
    };

    //========================================
    // モデルごとの輪郭色と線幅
    //========================================
    struct alignas(16) PaletteInfo
    {
        XMFLOAT4 colors[kMaxObjects];
        XMFLOAT4 widths[kMaxObjects];

        float renderWidth;
        float renderHeight;
        float depthTolerance;
        UINT objectCount;
    };

    static_assert(
        sizeof(PaletteInfo) == kMaxObjects * 32 + 16,
        "PaletteInfoのサイズが不正です。"
        );

    //========================================
    // タイル1個分の情報
    //========================================
    struct TileRecord
    {
        XMFLOAT4 rect;
        XMFLOAT4 info;
    };

    static_assert(
        sizeof(TileRecord) == 32,
        "TileRecordのサイズが不正です。"
        );

    //========================================
    // 描画対象になったFBXの情報
    //========================================
    struct SelectedObject
    {
        const FbxObject* object;

        // 画面上で必要な描画範囲
        D3D11_RECT rect;

        // 輪郭の半径
        int radius;
    };

    //========================================
    // 輪郭描画に必要なGPUリソース
    //========================================
    struct Renderer
    {
        // シェーダー3種類
        ComPtr<ID3D11PixelShader> maskPS;
        ComPtr<ID3D11VertexShader> tileVS;
        ComPtr<ID3D11PixelShader> compositePS;

        // 深度ステート
        ComPtr<ID3D11DepthStencilState> depthReadOnly;
        ComPtr<ID3D11DepthStencilState> depthDisabled;

        // ブレンドステート
        ComPtr<ID3D11BlendState> blendDisabled;
        ComPtr<ID3D11BlendState> alphaBlend;

        // ラスタライザーステート
        ComPtr<ID3D11RasterizerState> maskRaster;
        ComPtr<ID3D11RasterizerState> tileRaster;

        // 定数バッファ
        ComPtr<ID3D11Buffer> maskCB;
        ComPtr<ID3D11Buffer> screenCB;
        ComPtr<ID3D11Buffer> paletteCB;

        // タイル情報を格納するGPUバッファ
        ComPtr<ID3D11Buffer> tileBuffer;

        // 上記バッファをシェーダーから読むためのSRV
        ComPtr<ID3D11ShaderResourceView> tileSRV;

        // 共通IDマスク
        unique_ptr<RenderTarget> mask;

        // タイルごとの必要探索半径
        // 毎フレーム再利用する作業配列
        vector<UINT> tileRadii;

        // GPUへ送るタイル一覧
        // 毎フレーム再利用する作業配列
        vector<TileRecord> tileRecords;

        // 描画サイズ
        UINT width = 0;
        UINT height = 0;

        // タイル数
        UINT tileColumns = 0;
        UINT tileRows = 0;

        // 初期化状態
        bool ready = false;

        // 処理回数の統計
        SilhouetteOutlineRenderer::Statistics stats;
    };

    // このCPPで共通使用する実体
    Renderer g_renderer;

    //========================================
    // エラー表示
    //========================================
    void ShowError(const char* text)
    {
        MessageBox(
            NULL, text,
            "NOKO Outline Batch", MB_OK | MB_ICONERROR);
    }

    //========================================
    // ピクセルシェーダーを読み込む
    //========================================
    HRESULT LoadPS(
        const wchar_t* path,
        ComPtr<ID3D11PixelShader>& output)
    {
        ComPtr<ID3DBlob> blob;

        HRESULT result = D3DReadFileToBlob(
            path,
            blob.GetAddressOf()
        );

        if (FAILED(result))
        {
            return result;
        }

        return GetDevice()->CreatePixelShader(
            blob->GetBufferPointer(),
            blob->GetBufferSize(),
            nullptr,
            output.GetAddressOf()
        );
    }

    //========================================
    // 頂点シェーダーを読み込む
    //========================================
    HRESULT LoadVS(
        const wchar_t* path,
        ComPtr<ID3D11VertexShader>& output)
    {
        ComPtr<ID3DBlob> blob;

        HRESULT result = D3DReadFileToBlob(
            path,
            blob.GetAddressOf()
        );

        if (FAILED(result))
        {
            return result;
        }

        return GetDevice()->CreateVertexShader(
            blob->GetBufferPointer(),
            blob->GetBufferSize(),
            nullptr,
            output.GetAddressOf()
        );
    }

    //========================================
    // 定数バッファを作成する
    //========================================
    HRESULT MakeConstantBuffer(
        UINT byteWidth,
        ComPtr<ID3D11Buffer>& output)
    {
        D3D11_BUFFER_DESC desc = {};

        desc.ByteWidth = byteWidth;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags =
            D3D11_BIND_CONSTANT_BUFFER;

        return GetDevice()->CreateBuffer(
            &desc,
            nullptr,
            output.GetAddressOf()
        );
    }

    //========================================
    // 輪郭が必要なタイルを計算する
    //========================================
    const vector<TileRecord>& BuildTiles(
            const vector<SelectedObject>& objects,
            size_t begin,
            size_t end)
    {
        const UINT columns = g_renderer.tileColumns;

        const UINT rows = g_renderer.tileRows;

        // Rendererが保持する配列を再利用
        vector<UINT>& radii = g_renderer.tileRadii;

        // 必要な個数を用意してすべて0で初期化
        radii.assign(
            static_cast<size_t>(columns) * rows,
            0u
        );

        // タイルの出力先も再利用する
        vector<TileRecord>& result = g_renderer.tileRecords;

        // 前フレームの内容は消すが、
        // 確保済みのメモリ容量は残す
        result.clear();

        //====================================
        // オブジェクトの周辺タイルを探す
        //====================================

        for (size_t i = begin; i < end; ++i)
        {
            const SelectedObject& object =
                objects[i];

            // 無効な矩形は除外
            if (object.rect.left >=
                object.rect.right ||
                object.rect.top >=
                object.rect.bottom)
            {
                continue;
            }

            // 矩形をタイル番号へ変換する
            const UINT left =
                (std::max)(0L, object.rect.left)
                / kTileSize;

            const UINT top =
                (std::max)(0L, object.rect.top)
                / kTileSize;

            const UINT right =
                (static_cast<UINT>(
                    object.rect.right) - 1)
                / kTileSize;

            const UINT bottom =
                (static_cast<UINT>(
                    object.rect.bottom) - 1)
                / kTileSize;

            // 対象モデルの矩形が重なるタイルを記録
            for (UINT y = top;
                y <= bottom && y < rows;
                ++y)
            {
                for (UINT x = left;
                    x <= right && x < columns;
                    ++x)
                {
                    UINT& radius =
                        radii[y * columns + x];

                    radius = (std::max)(
                        radius,
                        static_cast<UINT>(object.radius)
                        );
                }
            }
        }

        //====================================
        // タイルを描画用の矩形にまとめる
        //====================================

        // 画面上から1行ずつ調べる
        for (UINT y = 0; y < rows; ++y)
        {
            UINT x = 0;

            while (x < columns)
            {
                const UINT radius =
                    radii[y * columns + x];

                // 半径0のタイルは描画不要
                if (radius == 0)
                {
                    ++x;
                    continue;
                }

                const UINT startX = x;

                // 同じ半径が続くタイルを横に結合
                while (x < columns &&
                    radii[y * columns + x] == radius)
                {
                    ++x;
                }

                TileRecord tile = {};

                // 結合した矩形のピクセル座標
                tile.rect = XMFLOAT4(
                    float(startX * kTileSize),
                    float(y * kTileSize),
                    float((std::min)(
                        x * kTileSize,
                        g_renderer.width
                        )),
                    float((std::min)(
                        (y + 1) * kTileSize,
                        g_renderer.height
                        ))
                );

                // この矩形で使う最大探索半径
                tile.info = XMFLOAT4(
                    float(radius),
                    0, 0, 0
                );

                result.push_back(tile);
            }
        }

        return result;
    }

    // ========================================
    // 複数のFBXの輪郭を一括描画する
    // ========================================
    bool RenderChunk(
        ID3D11DeviceContext* context,
        const vector<SelectedObject>& objects,
        size_t begin,
        size_t end)
    {
        // 対象がなければ何もしない
        if (begin == end)
        {
            return true;
        }

        const UINT count =
            static_cast<UINT>(end - begin);

        // Rendererが持つタイル配列をコピーせず参照として受け取る
        const vector<TileRecord>& tiles =
            BuildTiles(objects, begin, end);

        if (tiles.empty())
        {
            return true;
        }

        // 確保したタイル領域を超えていないか確認
        if (tiles.size() >
            static_cast<size_t>(g_renderer.tileColumns)
            * g_renderer.tileRows)
        {
            ShowError(
                "輪郭タイル数が確保領域を超えました。"
            );

            return false;
        }

        //====================================
        // GPUへのテクスチャ接続を解除
        //====================================

        ID3D11ShaderResourceView* nullPS[2] =
        {
            nullptr, nullptr
        };

        ID3D11ShaderResourceView* nullVS =
            nullptr;

        context->PSSetShaderResources(
            0, 2, nullPS
        );

        context->VSSetShaderResources(
            2, 1, &nullVS
        );

        //====================================
        // 共通IDマスクをクリア
        //====================================

        const float clearBlack[4] =
        {
            0, 0, 0, 0
        };

        g_renderer.mask->Clear(clearBlack);

        ++g_renderer.stats.maskClears;

        //====================================
        // マスク描画用の設定へ変更
        //====================================

        ID3D11RenderTargetView* maskRTV =
            g_renderer.mask->GetView();

        ID3D11DepthStencilView* sceneDSV =
            GetDefaultDSV()->GetView();

        // 描画先を共通IDマスクにする
        context->OMSetRenderTargets(
            1, &maskRTV, sceneDSV
        );

        // 深度検査はするが書き換えない
        context->OMSetDepthStencilState(
            g_renderer.depthReadOnly.Get(),
            0
        );

        const FLOAT factors[4] =
        {
            0, 0, 0, 0
        };

        // IDはアルファブレンドせず保存
        context->OMSetBlendState(
            g_renderer.blendDisabled.Get(),
            factors,
            0xffffffff
        );

        // シザーテストを有効にした状態
        context->RSSetState(
            g_renderer.maskRaster.Get()
        );

        // GSは使用しない
        context->GSSetShader(
            nullptr, nullptr, 0
        );

        // IDマスク用PS
        context->PSSetShader(
            g_renderer.maskPS.Get(),
            nullptr,
            0
        );

        // モデルIDを渡す定数バッファ
        ID3D11Buffer* maskCB =
            g_renderer.maskCB.Get();

        context->PSSetConstantBuffers(
            0, 1, &maskCB
        );

        //====================================
        // モデルごとの輪郭設定を準備
        //====================================

        PaletteInfo palette = {};

        palette.renderWidth =
            float(g_renderer.width);

        palette.renderHeight =
            float(g_renderer.height);

        palette.depthTolerance = 0.0001f;
        palette.objectCount = count;

        //====================================
        // すべてのFBXを共通マスクへ描画
        //====================================

        for (UINT index = 0;
            index < count;
            ++index)
        {
            const SelectedObject& item =
                objects[begin + index];

            // ID=0は背景用なので1から割り当て
            const UINT objectId = index + 1;

            MaskObjectInfo maskInfo = {};

            // R8_UNORMに記録するため0～1へ変換
            maskInfo.info.x =
                static_cast<float>(objectId) / 255.0f;

            // 現在のモデルIDをGPUへ送信
            context->UpdateSubresource(
                g_renderer.maskCB.Get(),
                0,
                nullptr,
                &maskInfo,
                0,
                0
            );

            // 現在のモデル周辺だけマスク描画
            context->RSSetScissorRects(
                1,
                &item.rect
            );

            // FBX本体をIDマスクへ描画
            item.object->DrawSilhouetteMask();

            // モデルごとの輪郭色
            palette.colors[index] =
                item.object->GetOutlineColor();

            // モデルごとの線幅
            palette.widths[index] = XMFLOAT4(
                float(item.radius),
                0, 0, 0
            );

            ++g_renderer.stats.visibleObjects;
        }

        //====================================
        // タイル情報をGPUへ送信
        //====================================

        D3D11_MAPPED_SUBRESOURCE mapped = {};

        HRESULT mappedResult = context->Map(
            g_renderer.tileBuffer.Get(),
            0,
            D3D11_MAP_WRITE_DISCARD,
            0,
            &mapped
        );

        if (FAILED(mappedResult))
        {
            ShowError(
                "輪郭タイルバッファの更新に失敗しました。"
            );

            return false;
        }

        // タイル情報をGPUバッファへコピー
        memcpy(
            mapped.pData,
            tiles.data(),
            sizeof(TileRecord) * tiles.size()
        );

        // GPUバッファの更新を終了
        context->Unmap(
            g_renderer.tileBuffer.Get(),
            0
        );

        // モデルごとの色と線幅をGPUへ送信
        context->UpdateSubresource(
            g_renderer.paletteCB.Get(),
            0,
            nullptr,
            &palette,
            0,
            0
        );

        //====================================
        // 描画先を画面へ戻す
        //====================================

        ID3D11RenderTargetView* backbufferRTV =
            GetDefaultRTV()->GetView();

        // 深度をSRVで読むためDSVを解除
        context->OMSetRenderTargets(
            1,
            &backbufferRTV,
            nullptr
        );

        // 輪郭合成では深度テストを無効化
        context->OMSetDepthStencilState(
            g_renderer.depthDisabled.Get(),
            0
        );

        // 輪郭色を背景へアルファ合成
        context->OMSetBlendState(
            g_renderer.alphaBlend.Get(),
            factors,
            0xffffffff
        );

        // タイル描画用のラスタライザー
        context->RSSetState(
            g_renderer.tileRaster.Get()
        );

        //====================================
        // 矩形を描くための準備
        //====================================

        // VS自身が頂点を生成する
        context->IASetInputLayout(nullptr);

        ID3D11Buffer* noVB = nullptr;
        UINT zero = 0;

        context->IASetVertexBuffers(
            0, 1,
            &noVB,
            &zero,
            &zero
        );

        // インデックスバッファは不要
        context->IASetIndexBuffer(
            nullptr,
            DXGI_FORMAT_UNKNOWN,
            0
        );

        // 三角形リスト
        context->IASetPrimitiveTopology(
            D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
        );

        // タイル生成用VS
        context->VSSetShader(
            g_renderer.tileVS.Get(),
            nullptr,
            0
        );

        // 輪郭合成用PS
        context->PSSetShader(
            g_renderer.compositePS.Get(),
            nullptr,
            0
        );

        context->GSSetShader(
            nullptr, nullptr, 0
        );

        //====================================
        // 定数バッファを接続
        //====================================

        ID3D11Buffer* screenCB =
            g_renderer.screenCB.Get();

        ID3D11Buffer* paletteCB =
            g_renderer.paletteCB.Get();

        // VSのb0に画面サイズ情報
        context->VSSetConstantBuffers(
            0, 1, &screenCB
        );

        // PSのb0に色と線幅の情報
        context->PSSetConstantBuffers(
            0, 1, &paletteCB
        );

        //====================================
        // タイル配列をVSへ接続
        //====================================

        ID3D11ShaderResourceView* rectSRV =
            g_renderer.tileSRV.Get();

        context->VSSetShaderResources(
            2, 1, &rectSRV
        );

        //====================================
        // マスクと深度をPSへ接続
        //====================================

        ID3D11ShaderResourceView* inputs[2] =
        {
            g_renderer.mask->GetResource(),
            GetDefaultDSV()->GetResource()
        };

        context->PSSetShaderResources(
            0, 2, inputs
        );

        //====================================
        // 必要な矩形を一括描画
        //====================================

        context->DrawInstanced(
            6,
            static_cast<UINT>(tiles.size()),
            0,
            0
        );

        ++g_renderer.stats.compositeDraws;

        g_renderer.stats.drawnTiles +=
            static_cast<UINT>(tiles.size());

        //====================================
        // 使用したSRVを解除
        //====================================

        context->PSSetShaderResources(
            0, 2, nullPS
        );

        context->VSSetShaderResources(
            2, 1, &nullVS
        );

        return true;
    }
}

namespace SilhouetteOutlineRenderer
{
    //========================================
    // 終了時にGPUリソースを解放
    //========================================
    void Shutdown()
    {
        // スマートポインタが保持する
        // GPUリソースを解放する
        g_renderer = Renderer();
    }

    //========================================
    // 画面サイズに合わせてGPUバッファを作る
    //========================================
    bool Resize(UINT width, UINT height)
    {
        // 初期化前、または画面サイズが0なら失敗
        if (!g_renderer.ready ||
            width == 0 ||
            height == 0)
        {
            return false;
        }

        // 既に同じサイズで作成済みなら何もしない
        if (g_renderer.width == width &&
            g_renderer.height == height &&
            g_renderer.mask &&
            g_renderer.tileBuffer)
        {
            return true;
        }

        //====================================
        // 古いGPUリソースを解放
        //====================================

        ID3D11ShaderResourceView* nullView =
            nullptr;

        GetContext()->PSSetShaderResources(
            0, 1, &nullView
        );

        g_renderer.mask.reset();
        g_renderer.tileSRV.Reset();
        g_renderer.tileBuffer.Reset();

        g_renderer.width = 0;
        g_renderer.height = 0;

        //====================================
        // R8_UNORM形式のマスクを作成
        //====================================

        unique_ptr<RenderTarget> mask(
            new RenderTarget()
        );

        HRESULT result = mask->Create(
            DXGI_FORMAT_R8_UNORM,
            width,
            height
        );

        if (FAILED(result))
        {
            ShowError(
                "共通IDマスクの作成に失敗しました。"
            );

            return false;
        }

        //====================================
        // タイル数を計算
        //====================================

        const UINT columns =
            (width + kTileSize - 1) / kTileSize;

        const UINT rows =
            (height + kTileSize - 1) / kTileSize;

        const UINT capacity = columns * rows;

        // 画面内の最大タイル数を基準にCPU作業配列の容量を確保する
        g_renderer.tileRadii.reserve(capacity);
        g_renderer.tileRecords.reserve(capacity);

        if (capacity == 0 ||
            capacity > UINT_MAX / sizeof(TileRecord))
        {
            ShowError(
                "輪郭タイルバッファのサイズが不正です。"
            );

            return false;
        }

        //====================================
        // タイル用のGPUバッファを作成
        //====================================

        D3D11_BUFFER_DESC bufferDesc = {};

        bufferDesc.ByteWidth =
            capacity * sizeof(TileRecord);

        // 内容を毎フレーム更新する
        bufferDesc.Usage = D3D11_USAGE_DYNAMIC;

        // シェーダーから読み取る
        bufferDesc.BindFlags =
            D3D11_BIND_SHADER_RESOURCE;

        // CPUから書き込めるようにする
        bufferDesc.CPUAccessFlags =
            D3D11_CPU_ACCESS_WRITE;

        // 構造体の配列として扱う
        bufferDesc.MiscFlags =
            D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;

        // 1つの構造体のバイト数
        bufferDesc.StructureByteStride =
            sizeof(TileRecord);

        result = GetDevice()->CreateBuffer(
            &bufferDesc,
            nullptr,
            g_renderer.tileBuffer.GetAddressOf()
        );

        if (FAILED(result))
        {
            ShowError(
                "タイル用GPUバッファの作成に失敗しました。"
            );

            return false;
        }

        //====================================
        // タイルバッファのSRVを作成
        //====================================

        D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};

        srvDesc.Format = DXGI_FORMAT_UNKNOWN;

        srvDesc.ViewDimension =
            D3D11_SRV_DIMENSION_BUFFER;

        srvDesc.Buffer.FirstElement = 0;
        srvDesc.Buffer.NumElements = capacity;

        result =
            GetDevice()->CreateShaderResourceView(
                g_renderer.tileBuffer.Get(),
                &srvDesc,
                g_renderer.tileSRV.GetAddressOf()
            );

        if (FAILED(result))
        {
            ShowError(
                "タイル用SRVの作成に失敗しました。"
            );

            return false;
        }

        //====================================
        // 新しいリソースを保持
        //====================================

        g_renderer.mask = move(mask);

        g_renderer.width = width;
        g_renderer.height = height;

        g_renderer.tileColumns = columns;
        g_renderer.tileRows = rows;

        //====================================
        // 画面サイズ情報をGPUへ送信
        //====================================

        const ScreenInfo screenInfo =
        {
            1.0f / float(width),
            1.0f / float(height),
            0,
            0
        };

        GetContext()->UpdateSubresource(
            g_renderer.screenCB.Get(),
            0,
            nullptr,
            &screenInfo,
            0,
            0
        );

        return true;
    }

    //========================================
    // GPUリソースを最初に生成する
    //========================================
    bool Initialize()
    {
        //====================================
        // 古いリソースを解放
        //====================================

        Shutdown();

        // DirectX11の基本リソースを確認
        if (!GetDevice() ||
            !GetContext() ||
            !GetDefaultDSV() ||
            !GetDefaultRTV())
        {
            return false;
        }

        // 深度画像をシェーダーから読めるか確認
        if (!GetDefaultDSV()->GetResource())
        {
            ShowError(
                "シーン深度のSRVがありません。"
            );

            return false;
        }

        //====================================
        // シェーダー3種類を読み込む
        //====================================

        if (FAILED(LoadPS(
            L"Assets/Shaders/Compiled/"
            L"SilhouetteBatchMaskPS.cso",
            g_renderer.maskPS)) ||

            FAILED(LoadVS(
                L"Assets/Shaders/Compiled/"
                L"SilhouetteBatchTileVS.cso",
                g_renderer.tileVS)) ||

            FAILED(LoadPS(
                L"Assets/Shaders/Compiled/"
                L"SilhouetteBatchCompositePS.cso",
                g_renderer.compositePS)))
        {
            ShowError(
                "輪郭用シェーダーの読み込みに失敗しました。"
            );

            return false;
        }

        //====================================
        // 深度ステートを作成
        //====================================

        D3D11_DEPTH_STENCIL_DESC depth = {};

        // マスク描画では深度テストを行う
        depth.DepthEnable = TRUE;

        // 元のシーン深度は変更しない
        depth.DepthWriteMask =
            D3D11_DEPTH_WRITE_MASK_ZERO;

        depth.DepthFunc =
            D3D11_COMPARISON_LESS_EQUAL;

        if (FAILED(
            GetDevice()->CreateDepthStencilState(
                &depth,
                g_renderer.depthReadOnly.GetAddressOf()
            )))
        {
            return false;
        }

        // 輪郭合成用は深度テストを無効化
        depth.DepthEnable = FALSE;
        depth.DepthFunc =
            D3D11_COMPARISON_ALWAYS;

        if (FAILED(
            GetDevice()->CreateDepthStencilState(
                &depth,
                g_renderer.depthDisabled.GetAddressOf()
            )))
        {
            return false;
        }

        //====================================
        // ブレンドステートを作成
        //====================================

        D3D11_BLEND_DESC blend = {};

        blend.RenderTarget[0].RenderTargetWriteMask =
            D3D11_COLOR_WRITE_ENABLE_ALL;

        // マスク描画ではブレンド不要
        blend.RenderTarget[0].SrcBlend =
            D3D11_BLEND_ONE;

        blend.RenderTarget[0].DestBlend =
            D3D11_BLEND_ZERO;

        blend.RenderTarget[0].BlendOp =
            D3D11_BLEND_OP_ADD;

        blend.RenderTarget[0].SrcBlendAlpha =
            D3D11_BLEND_ONE;

        blend.RenderTarget[0].DestBlendAlpha =
            D3D11_BLEND_ZERO;

        blend.RenderTarget[0].BlendOpAlpha =
            D3D11_BLEND_OP_ADD;

        if (FAILED(GetDevice()->CreateBlendState(
            &blend,
            g_renderer.blendDisabled.GetAddressOf()
        )))
        {
            return false;
        }

        // 輪郭合成はアルファブレンド
        blend.RenderTarget[0].BlendEnable = TRUE;

        blend.RenderTarget[0].SrcBlend =
            D3D11_BLEND_SRC_ALPHA;

        blend.RenderTarget[0].DestBlend =
            D3D11_BLEND_INV_SRC_ALPHA;

        blend.RenderTarget[0].SrcBlendAlpha =
            D3D11_BLEND_ONE;

        blend.RenderTarget[0].DestBlendAlpha =
            D3D11_BLEND_INV_SRC_ALPHA;

        if (FAILED(GetDevice()->CreateBlendState(
            &blend,
            g_renderer.alphaBlend.GetAddressOf()
        )))
        {
            return false;
        }

        //====================================
        // ラスタライザーを作成
        //====================================

        D3D11_RASTERIZER_DESC raster = {};

        raster.FillMode =
            D3D11_FILL_SOLID;

        raster.FrontCounterClockwise = FALSE;

        raster.CullMode =
            D3D11_CULL_BACK;

        raster.DepthClipEnable = TRUE;

        // FBXマスク描画ではシザーテストを使用
        raster.ScissorEnable = TRUE;

        if (FAILED(
            GetDevice()->CreateRasterizerState(
                &raster,
                g_renderer.maskRaster.GetAddressOf()
            )))
        {
            return false;
        }

        // タイル矩形では両面を描画
        raster.CullMode =
            D3D11_CULL_NONE;

        // タイル自身が描画範囲を限定する
        raster.ScissorEnable = FALSE;

        if (FAILED(
            GetDevice()->CreateRasterizerState(
                &raster,
                g_renderer.tileRaster.GetAddressOf()
            )))
        {
            return false;
        }

        //====================================
        // 定数バッファを作成
        //====================================

        if (FAILED(MakeConstantBuffer(
            sizeof(MaskObjectInfo),
            g_renderer.maskCB)) ||

            FAILED(MakeConstantBuffer(
                sizeof(ScreenInfo),
                g_renderer.screenCB)) ||

            FAILED(MakeConstantBuffer(
                sizeof(PaletteInfo),
                g_renderer.paletteCB)))
        {
            ShowError(
                "輪郭用定数バッファの作成に失敗しました。"
            );

            return false;
        }

        //====================================
        // 画面サイズに合わせてリソースを作成
        //====================================

        g_renderer.ready = true;

        if (!Resize(
            GetRenderWidth(),
            GetRenderHeight()))
        {
            g_renderer.ready = false;
            return false;
        }

        return true;
    }

    //====================================
    // 複数FBXの輪郭をまとめて描画する
    //====================================
    void DrawBatch(
        const vector<const FbxObject*>& objects)
    {
        //====================================
        // 統計情報を初期化
        //====================================

        g_renderer.stats = Statistics();

        g_renderer.stats.submittedObjects =
            static_cast<unsigned int>(
                objects.size()
                );

        // 描画対象がなければ終了
        if (!g_renderer.ready ||
            objects.empty())
        {
            return;
        }

        //====================================
        // 画面サイズを確認
        //====================================

        const UINT width = GetRenderWidth();
        const UINT height = GetRenderHeight();

        if (width == 0 || height == 0)
        {
            return;
        }

        if (!Resize(width, height))
        {
            return;
        }

        if (!GetDefaultDSV() ||
            !GetDefaultDSV()->GetResource() ||
            !GetDefaultRTV())
        {
            return;
        }

        ID3D11DeviceContext* context =
            GetContext();

        if (!context)
        {
            return;
        }

        //====================================
        // 輪郭描画が必要なFBXを抽出
        //====================================

        vector<SelectedObject> selected;

        selected.reserve(objects.size());

        for (const FbxObject* object : objects)
        {
            if (!object ||
                !object->IsOutlineEnabled())
            {
                continue;
            }

            SelectedObject entry = {};

            entry.object = object;

            // 輪郭幅を1～8に制限
            entry.radius = (std::max)(
                1,
                (std::min)(
                    int(kMaxOutlineRadius),
                    object->GetOutlineWidth()
                    )
                );

            // モデルの画面上の矩形を計算
            if (!object->GetOutlineScreenRect(
                entry.rect,
                width,
                height,
                entry.radius))
            {
                continue;
            }

            selected.push_back(entry);
        }

        if (selected.empty())
        {
            return;
        }

        //====================================
        // 現在のDirectX11描画状態を保存
        //====================================

        SavedPipelineState restore(context);

        //====================================
        // 最大128体ずつに分けて描画
        //====================================

        for (size_t begin = 0;
            begin < selected.size();
            begin += kMaxObjects)
        {
            const size_t end = (std::min)(
                selected.size(),
                begin + kMaxObjects
                );

            // 今回のバッチを描画
            if (!RenderChunk(
                context,
                selected,
                begin,
                end))
            {
                break;
            }
        }

        // 関数終了時にrestoreの
        // デストラクタが自動実行される
    }

    // ========================================
    // 従来コードとの互換用
    // ========================================

    void Draw(const FbxObject& object)
    {
        // 1体分だけvectorへ格納
        const vector<const FbxObject*> single(
            1, &object
        );

        DrawBatch(single);
    }

    // ========================================
    // 最新の描画統計を取得
    // ========================================

    Statistics GetLastStatistics()
    {
        return g_renderer.stats;
    }
}
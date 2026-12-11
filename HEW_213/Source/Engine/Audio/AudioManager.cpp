#include "AudioManager.h"

#include <Windows.h>
#include <xaudio2.h>
#include <objbase.h>

#include <array>
#include <vector>
#include <fstream>
#include <cstring>
#include <cstdint>

#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "ole32.lib")

using namespace std;

namespace
{
    //========================================
    // 音声データ
    //========================================
    struct SoundData
    {
        WAVEFORMATEX format = {};
        vector<BYTE> data;
    };

    //========================================
    // XAudio2の管理
    //========================================
    IXAudio2* g_pXAudio2 = nullptr;
    IXAudio2MasteringVoice* g_pMasterVoice = nullptr;

    bool g_comInitialized = false;

    //========================================
    // サウンドの管理
    //========================================
    constexpr size_t kSoundCount =
        static_cast<size_t>(SoundID::Count);

    constexpr size_t kMaxSECount = 64;

    array<SoundData, kSoundCount> g_sounds;

    // 現在再生しているBGM
    IXAudio2SourceVoice* g_pBGM = nullptr;

    SoundID g_currentBGM = SoundID::Count;

    // 現在再生しているSE
    vector<IXAudio2SourceVoice*> g_seVoices;

    // SoundIDと音源ファイルの対応
    const char* const g_soundPaths[] =
    {
        "Assets/Audio/BGM/Title.wav",
        "Assets/Audio/BGM/Gameplay.wav",
        "Assets/Audio/BGM/Result.wav",

        "Assets/Audio/SE/Launch.wav",
        "Assets/Audio/SE/Hit.wav",
        "Assets/Audio/SE/EnemyDead.wav",
        "Assets/Audio/SE/BossDead.wav",
        "Assets/Audio/SE/Decide.wav",
        "Assets/Audio/SE/BreakGimmick1.wav",
        "Assets/Audio/SE/BreakGimmick2.wav"
    };

    static_assert(
        sizeof(g_soundPaths) / sizeof(g_soundPaths[0])
        == kSoundCount,
        "SoundID count mismatch."
        );

    //========================================
    // 4バイトの数値を読み取る
    //========================================
    uint32_t ReadUInt32(const BYTE* pData)
    {
        uint32_t value = 0;

        memcpy(&value, pData, sizeof(value));

        return value;
    }

    //========================================
    // WAVファイルの読み込み
    //========================================
    bool LoadWave(
        const char* filePath,
        SoundData& sound)
    {
        ifstream file(
            filePath,
            ios::binary | ios::ate
        );

        if (!file)
        {
            return false;
        }

        const streamoff fileSize = file.tellg();

        if (fileSize < 12 ||
            fileSize > XAUDIO2_MAX_BUFFER_BYTES)
        {
            return false;
        }

        vector<BYTE> bytes(
            static_cast<size_t>(fileSize)
        );

        file.seekg(0, ios::beg);

        if (!file.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<streamsize>(bytes.size())))
        {
            return false;
        }

        // WAVファイルか確認する
        if (memcmp(bytes.data(), "RIFF", 4) != 0 ||
            memcmp(bytes.data() + 8, "WAVE", 4) != 0)
        {
            return false;
        }

        bool formatFound = false;
        size_t dataOffset = 0;
        size_t dataSize = 0;

        // WAV内部のチャンクを順番に調べる
        size_t offset = 12;

        while (offset + 8 <= bytes.size())
        {
            const BYTE* pChunk =
                bytes.data() + offset;

            const uint32_t chunkSize =
                ReadUInt32(pChunk + 4);

            const size_t chunkStart =
                offset + 8;

            if (chunkSize >
                bytes.size() - chunkStart)
            {
                return false;
            }

            // 音声形式
            if (memcmp(pChunk, "fmt ", 4) == 0)
            {
                if (chunkSize < 16)
                {
                    return false;
                }

                memcpy(
                    &sound.format,
                    bytes.data() + chunkStart,
                    16
                );

                sound.format.cbSize = 0;
                formatFound = true;
            }

            // 音声本体
            if (memcmp(pChunk, "data", 4) == 0)
            {
                dataOffset = chunkStart;
                dataSize = chunkSize;
            }

            // 次のチャンクへ進む
            // 奇数サイズの場合はパディングも考慮する
            offset = chunkStart
                + chunkSize
                + (chunkSize % 2);
        }

        // 今回は16bit PCMのWAVに限定する
        if (!formatFound ||
            dataSize == 0 ||
            sound.format.wFormatTag != WAVE_FORMAT_PCM ||
            sound.format.wBitsPerSample != 16 ||
            sound.format.nChannels < 1 ||
            sound.format.nChannels > 2 ||
            sound.format.nSamplesPerSec == 0 ||
            sound.format.nBlockAlign !=
            sound.format.nChannels * 2 ||
            dataSize % sound.format.nBlockAlign != 0)
        {
            return false;
        }

        // 音声本体を保存する
        sound.data.assign(
            bytes.begin() + dataOffset,
            bytes.begin() + dataOffset + dataSize
        );

        return true;
    }

    //========================================
    // サウンドの再生
    //========================================
    IXAudio2SourceVoice* CreateVoice(
        SoundID sound,
        float volume,
        bool loop)
    {
        if (!g_pXAudio2)
        {
            return nullptr;
        }

        const size_t index =
            static_cast<size_t>(sound);

        if (index >= g_sounds.size())
        {
            return nullptr;
        }

        const SoundData& soundData =
            g_sounds[index];

        if (soundData.data.empty())
        {
            return nullptr;
        }

        IXAudio2SourceVoice* pVoice = nullptr;

        HRESULT hr =
            g_pXAudio2->CreateSourceVoice(
                &pVoice,
                &soundData.format
            );

        if (FAILED(hr))
        {
            return nullptr;
        }

        // 再生する音声データを設定する
        XAUDIO2_BUFFER buffer = {};

        buffer.Flags = XAUDIO2_END_OF_STREAM;

        buffer.AudioBytes =
            static_cast<UINT32>(
                soundData.data.size()
                );

        buffer.pAudioData =
            soundData.data.data();

        // BGMの場合は無限ループ
        buffer.LoopCount =
            loop ? XAUDIO2_LOOP_INFINITE : 0;

        hr = pVoice->SubmitSourceBuffer(&buffer);

        if (FAILED(hr))
        {
            pVoice->DestroyVoice();

            return nullptr;
        }

        pVoice->SetVolume(volume);

        // 再生開始
        hr = pVoice->Start();

        if (FAILED(hr))
        {
            pVoice->DestroyVoice();

            return nullptr;
        }

        return pVoice;
    }
}

//========================================
// 初期化
//========================================
bool AudioManager::Initialize()
{
    if (g_pXAudio2)
    {
        return true;
    }

    HRESULT hr = CoInitializeEx(
        nullptr,
        COINIT_MULTITHREADED
    );

    if (SUCCEEDED(hr))
    {
        g_comInitialized = true;
    }
    else if (hr != RPC_E_CHANGED_MODE)
    {
        return false;
    }

    // XAudio2本体の作成
    hr = XAudio2Create(
        &g_pXAudio2,
        0,
        XAUDIO2_DEFAULT_PROCESSOR
    );

    if (FAILED(hr))
    {
        Shutdown();

        return false;
    }

    // 音声の出力先を作成する
    hr = g_pXAudio2->CreateMasteringVoice(
        &g_pMasterVoice
    );

    if (FAILED(hr))
    {
        Shutdown();

        return false;
    }

    // 起動時に音源をまとめて読み込む
    for (size_t i = 0; i < kSoundCount; ++i)
    {
        if (!LoadWave(
            g_soundPaths[i],
            g_sounds[i]))
        {
            OutputDebugStringA(
                "[AudioManager] WAV load failed: "
            );

            OutputDebugStringA(g_soundPaths[i]);
            OutputDebugStringA("\n");
        }
    }

    return true;
}

//========================================
// 終了処理
//========================================
void AudioManager::Shutdown()
{
    StopAll();

    // 音声データを解放する
    g_sounds = {};

    if (g_pMasterVoice)
    {
        g_pMasterVoice->DestroyVoice();
        g_pMasterVoice = nullptr;
    }

    if (g_pXAudio2)
    {
        g_pXAudio2->Release();
        g_pXAudio2 = nullptr;
    }

    if (g_comInitialized)
    {
        CoUninitialize();

        g_comInitialized = false;
    }
}

//========================================
// 毎フレーム更新
//========================================
void AudioManager::Update()
{
    auto it = g_seVoices.begin();

    while (it != g_seVoices.end())
    {
        XAUDIO2_VOICE_STATE state = {};

        (*it)->GetState(&state);

        // 再生が終了したSEを解放する
        if (state.BuffersQueued == 0)
        {
            (*it)->DestroyVoice();

            it = g_seVoices.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

//========================================
// BGM再生
//========================================
void AudioManager::PlayBGM(
    SoundID sound,
    float volume)
{
    // 同じBGMを繰り返し再生しない
    if (g_currentBGM == sound)
    {
        return;
    }

    // 現在のBGMを停止する
    StopBGM();

    g_currentBGM = sound;

    // ループ再生する
    g_pBGM = CreateVoice(
        sound,
        volume,
        true
    );
}

//========================================
// BGM停止
//========================================
void AudioManager::StopBGM()
{
    if (g_pBGM)
    {
        g_pBGM->DestroyVoice();

        g_pBGM = nullptr;
    }

    g_currentBGM = SoundID::Count;
}

//========================================
// SE再生
//========================================
void AudioManager::PlaySE(
    SoundID sound,
    float volume)
{
    // 同時再生数の上限を確認する
    if (g_seVoices.size() >= kMaxSECount)
    {
        return;
    }

    IXAudio2SourceVoice* pVoice =
        CreateVoice(sound, volume, false);

    if (pVoice)
    {
        g_seVoices.push_back(pVoice);
    }
}

//========================================
// 全サウンド停止
//========================================
void AudioManager::StopAll()
{
    StopBGM();

    for (auto* pVoice : g_seVoices)
    {
        pVoice->DestroyVoice();
    }

    g_seVoices.clear();
}
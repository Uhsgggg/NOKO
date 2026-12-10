#ifndef __AUDIO_MANAGER_H__
#define __AUDIO_MANAGER_H__

// サウンドの識別番号
enum class SoundID
{
    // BGM
    TitleBGM,
    GameplayBGM,
    ResultBGM,

    // SE
    Launch,
    Hit,
    EnemyDead,
    BossDead,
    Decide,
    Explosion1,
    Explosion2,

    Count
};

namespace AudioManager
{
    // 初期化・終了・更新
    bool Initialize();
    void Shutdown();
    void Update();

    // BGM
    void PlayBGM(SoundID sound, float volume = 0.3f);
    void StopBGM();

    // SE
    void PlaySE(SoundID sound, float volume = 0.7f);

    // 全サウンドの停止
    void StopAll();
}

#endif
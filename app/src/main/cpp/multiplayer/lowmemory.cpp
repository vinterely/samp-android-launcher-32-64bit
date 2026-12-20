#include "main.h"
#include "../game/game.h"
#include "net/netgame.h"
#include "audiostream.h"
#include <android/log.h>

extern CGame *pGame;
extern CNetGame *pNetGame;
extern CAudioStream* pAudioStream;

extern "C" JNIEXPORT void JNICALL Java_com_nvidia_devtech_NvEventQueueActivity_lowMemoryEvent(JNIEnv* env, jobject thiz)
{
    __android_log_print(ANDROID_LOG_INFO, "SAMP", "lowMemoryEvent: freeing cached resources");

    if(pNetGame && pNetGame->GetTextDrawPool())
        pNetGame->GetTextDrawPool()->Delete(2047);

    if(pAudioStream)
        pAudioStream->Stop(true);
}
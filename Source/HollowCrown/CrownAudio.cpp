#include "CrownGame.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
void ACrownGameMode::TickAmbience()
{
    if(IsRunningCommandlet()||FParse::Param(FCommandLine::Get(),TEXT("nosound")))return;
    constexpr int32 Rate=22050;
    if(!AmbienceSound) {
        AmbienceSound=NewObject<USoundWaveProcedural>(this);AmbienceSound->SetSampleRate(Rate);AmbienceSound->NumChannels=1;AmbienceSound->Duration=INDEFINITELY_LOOPING_DURATION;AmbienceSound->SoundGroup=SOUNDGROUP_Default;
    }
    if(AmbienceSound->GetAvailableAudioByteCount()<Rate*4) {
        TArray<int16> Samples;Samples.SetNumUninitialized(Rate*10);
        for(int32 I=0;I<Samples.Num();I++,AmbienceSample++) {
            float T=AmbienceSample/float(Rate);WindNoise=WindNoise*.982f+FMath::FRandRange(-1.f,1.f)*.018f;
            float Air=WindNoise*(.45f+.25f*FMath::Sin(T*.31f));
            float Drone=FMath::Sin(T*2*PI*55.f)*.07f+FMath::Sin(T*2*PI*82.41f)*.03f+FMath::Sin(T*2*PI*110.13f)*.015f;
            Samples[I]=int16((Air+Drone)*6500);
        }
        AmbienceSound->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    }
    if(!AmbienceAudio)AmbienceAudio=UGameplayStatics::SpawnSound2D(this,AmbienceSound,.22f,1.f,0.f,nullptr,false,false);
    if(AmbienceAudio)AmbienceAudio->SetVolumeMultiplier(bAudio?.22f:0.f);
}

#include "River.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
 constexpr int SampleRateHz=24000;
 // Generate short, original mono effects. The release and attack avoid clicks.
 TArray<int16> MakeCue(EStreetCue Kind,int Weight)
 {
  const float Seconds=Kind==EStreetCue::Paid?.37f:Kind==EStreetCue::Drop?.21f:.135f;
  TArray<int16> PCM;
  PCM.SetNumUninitialized(FMath::RoundToInt(Seconds*SampleRateHz));
  FRandomStream Random(Weight+9);
  float Dust=0;
  for(int I=0;I<PCM.Num();I++){
   float T=float(I)/SampleRateHz;
   float Pulse=2*PI*T;
   float A=0;
   switch(Kind){
    case EStreetCue::Drop:
     Dust=Dust*.74f+Random.FRandRange(-.26f,.26f);
     A=.58f*FMath::Sin(Pulse*(148-Weight*2-85*T))*FMath::Exp(-26*T)
       +Dust*.84f*FMath::Exp(-42*T)+.21f*FMath::Sin(Pulse*294)*FMath::Exp(-36*T);
     break;
    case EStreetCue::Paid:
     A=.28f*FMath::Sin(Pulse*659)*FMath::Exp(-15*T);
     if(T>.09f)A+=.33f*FMath::Sin((T-.09f)*2*PI*988)*FMath::Exp(-13*(T-.09f));
     break;
    case EStreetCue::Undo:
     A=.29f*FMath::Sin(Pulse*(560-1430*T))*FMath::Exp(-15*T);
     break;
    case EStreetCue::Match:
     A=.29f*FMath::Sin(Pulse*784)*FMath::Exp(-18*T);
     break;
    case EStreetCue::Miss:
     A=.22f*(FMath::Sin(Pulse*185)+FMath::Sin(Pulse*196))*FMath::Exp(-17*T);
     break;
   }
   float Edge=FMath::Clamp(FMath::Min(T,Seconds-T)*450.f,0.f,1.f);
   PCM[I]=int16(FMath::Clamp(A*Edge,-1.f,1.f)*22000);
  }
  return PCM;
 }
}
void ARiverHUD::Cue(EStreetCue Kind,int Weight)
{
 if(Testing||Muted)return;
 auto Samples=MakeCue(Kind,Weight);
 auto* Wave=NewObject<USoundWaveProcedural>(this);
 Wave->NumChannels=1;
 Wave->SetSampleRate(SampleRateHz);
 Wave->Duration=float(Samples.Num())/SampleRateHz;
 Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
 if(auto* Component=UGameplayStatics::SpawnSound2D(this,Wave,.55f))
  Component->StopDelayed(Wave->Duration+.045f);
}
bool ARiverHUD::CueTest()
{
 for(auto Type:{EStreetCue::Drop,EStreetCue::Undo,EStreetCue::Paid,EStreetCue::Match,EStreetCue::Miss}){
  auto Samples=MakeCue(Type,14);
  int Max=0;
  for(int16 Sample:Samples)Max=FMath::Max(Max,FMath::Abs(int(Sample)));
  if(Samples.Num()<2000||Samples[0]!=0||FMath::Abs(int(Samples.Last()))>180||Max<1000||Max>22000)return false;
 }
 return MakeCue(EStreetCue::Drop,3)!=MakeCue(EStreetCue::Drop,20);
}

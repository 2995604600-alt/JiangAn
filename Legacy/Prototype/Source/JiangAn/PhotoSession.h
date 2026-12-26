#pragma once
#include "CoreMinimal.h"

struct FPhotoSession
{
 bool Active=false;
 int Client=0,Who=4,Backdrop=0,Good=0,Total=0,Shots=0;
 float Yaw=0,Zoom=1;

 int TargetWho() const { return Client==0?4:Client==1?5:2; }
 int TargetBackdrop() const { return Client; }
 float TargetYaw() const { return Client==0?25.f:Client==1?-20.f:35.f; }
 float TargetZoom() const { return Client==0?1.1f:Client==1?.9f:1.15f; }
 void Begin()
 {
  Active=true;Client=0;Who=4;Backdrop=0;Good=Total=Shots=0;
  Yaw=TargetYaw();Zoom=TargetZoom();
 }
 int Score() const
 {
  int Result=(Who==TargetWho()?30:0)+(Backdrop==TargetBackdrop()?30:0);
  Result+=FMath::RoundToInt(20*FMath::Clamp(1-FMath::Abs(Yaw-TargetYaw())/60.f,0.f,1.f));
  Result+=FMath::RoundToInt(20*FMath::Clamp(1-FMath::Abs(Zoom-TargetZoom())/.5f,0.f,1.f));
  return Result;
 }
 int Capture()
 {
  int Points=Score();
  Total+=6+FMath::RoundToInt(Points*.14f);
  Good+=Points>=80;
  ++Shots;
  return Points;
 }
 void Next()
 {
  if(Shots>=3)return;
  ++Client;Who=TargetWho();Backdrop=TargetBackdrop();Yaw=TargetYaw();Zoom=TargetZoom();
 }
 bool Complete() const { return Shots>=3; }
 static bool Test()
 {
  FPhotoSession P;P.Begin();
  if(P.Score()!=100)return false;
  P.Capture();P.Next();
  if(P.Score()!=100)return false;
  P.Who=0;P.Backdrop=2;P.Capture();P.Next();
  if(P.Score()!=100)return false;
  P.Capture();
  return P.Complete()&&P.Good==2&&P.Shots==3&&P.Total==52;
 }
};

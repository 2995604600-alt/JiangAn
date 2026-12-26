#include "TownStage.h"
#include "Crossing.h"
#include "Components/SceneComponent.h"

void ATownStage::ClearPier()
{
 for(int K=0;K<3;K++){
  int& Id=PierGuests[K];
  if(Id>=0){People[Id].Relax();People[Id].Root->SetVisibility(false,true);}
  Id=-1;
  Cases[K]->SetVisibility(false);
  Barriers[K]->SetVisibility(false);
 }
 Launch->SetVisibility(false);
 Carry=false;Skin.LoadKg=0;
 WaitingForBag=true;Sail=Approach=Boarding=0;
}
bool ATownStage::GateRaised(int Lane) const
{
 return Lane>=0&&Lane<3&&Barriers[Lane]->IsVisible()&&FMath::Abs(Barriers[Lane]->GetRelativeRotation().Yaw)>80;
}
bool ATownStage::HasCase(int Index) const
{
 return Index>=0&&Index<3&&Cases[Index]->IsVisible();
}
void ATownStage::AtPier(const FCrossing& Job,float Dt)
{
 bool Leaving=!Job.Active()&&Job.Round==3;
 bool Walk=Job.Stage==EPierWork::Boarding;
 if(Leaving)Sail+=Dt;
 float Away=FMath::SmoothStep(.67f,5.f,Sail);
 float Return=FMath::SmoothStep(5.f,9.f,Sail);
 float Bob=FMath::Sin(Time*1.65f)*2.6f;
 FVector Deck(250+58*Away*(1-Return),Sail<5?1680*Away:-1680*(1-Return),Bob);
 Launch->SetVisibility(true);Launch->SetRelativeLocation(Deck);
 for(int K=0;K<3;K++){
  bool Open=Walk&&Job.Gate(Job.Round)==K;
  Barriers[K]->SetVisibility(true);
  Barriers[K]->SetRelativeRotation(FMath::RInterpConstantTo(Barriers[K]->GetRelativeRotation(),FRotator(0,Open?-87:0,0),Dt,210));
 }
 // Everyone who already crossed keeps their seat and luggage until the launch leaves.
 for(int K=0;K<Job.Round;K++){
  int Id=PierGuests[K];
  if(Id<0)continue;
  auto& Guest=People[Id];
  if(Sail>=4.7f){
   Guest.Relax();Guest.Root->SetVisibility(false,true);Cases[K]->SetVisibility(false);PierGuests[K]=-1;
   continue;
  }
  double Across=(Job.Gate(K)-1)*310;
  float Sink=54-Guest.Root->GetRelativeScale3D().Z*88;
  Guest.Root->SetRelativeLocationAndRotation(Deck+FVector(47,Across,Sink),FRotator(0,180,0));
  Guest.Chest->SetRelativeLocation(FVector(0,0,88+.45*FMath::Sin(Time*2+Id)));
  Guest.Head->SetRelativeRotation(FRotator(1,12*FMath::Sin(.91f*Time+K),0));
  for(int J=0;J<2;J++){
   Guest.Leg[J]->SetRelativeRotation(FRotator(87,0,0));
   Guest.Shin[J]->SetRelativeRotation(FRotator(-89,0,0));
   Guest.Arm[J]->SetRelativeRotation(FRotator(24,0,0));
   Guest.Elbow[J]->SetRelativeRotation(FRotator(J&&Sail>.1f?96+22*FMath::Sin(Time*8):33,0,0));
   Guest.Wrist[J]->SetRelativeRotation(FRotator(-12,0,0));
  }
  Cases[K]->SetRelativeLocationAndRotation(Deck+FVector(13,Across+54,16),FRotator::ZeroRotator);
 }
 if(!Job.Active())return;
 int K=Job.Round,Id=Job.Rider(K);
 auto& Guest=People[Id];
 if(PierGuests[K]<0){
  PierGuests[K]=Id;Approach=Boarding=0;WaitingForBag=true;
  Guest.Relax();Guest.Root->SetVisibility(true,true);
 }
 auto Start=[](float U){return FVector2D(-102-230*U,-348+195*U);};
 auto Before=Start(Approach);
 Approach=FMath::Min(1.f,Approach+Dt*.68f);
 auto Now=Start(Approach);
 double GateX=(Job.Gate(K)-1)*310;
 float Progress=0,Sit=0;
 if(Walk){
  const FVector2D Doorstep(GateX,72);
  double Run=(Doorstep-Start(1)).Size();
  auto WalkTo=[&](double U){
   double Dist=U*(Run+225);
   return Dist<Run?FMath::Lerp(Start(1),Doorstep,Dist/Run):Doorstep+FVector2D(0,Dist-Run);
  };
  if(Boarding==0)BagOrigin=Cases[K]->GetRelativeTransform();
  Before=WalkTo(Boarding);
  Boarding=FMath::Min(1.f,Boarding+float(Dt*215/(Run+225)));
  Now=WalkTo(Boarding);
  // Release only near the gangway, irrespective of how long the diagonal walk is.
  Progress=FMath::SmoothStep(-72.f,18.f,float(Boarding*(Run+225)-Run));
  WaitingForBag=Progress<.52f;
  Sit=FMath::SmoothStep(206.f,297.f,float(Now.Y));
 }
 AnimateLocal(Id,Now,Now-Before,true,Dt);
 auto* Bag=Cases[K];
 Bag->SetVisibility(true);
 if(Walk){
  FVector Dest=Progress>0?Guest.Cradle(.14f):BagOrigin.GetLocation();
  FVector From=BagOrigin.GetLocation();
  FVector Pos=FMath::Lerp(From,Dest,Progress)+FVector(0,0,15*FMath::Sin(PI*Progress));
  FQuat Rot=FQuat::Slerp(BagOrigin.GetRotation(),Guest.Root->GetRelativeRotation().Quaternion(),Progress);
  if(Sit>0){
   // Turn before settling on the bench and set the case down beside it.
   float Turn=FMath::SmoothStep(0.f,.7f,Sit);
   float Lower=FMath::SmoothStep(.42f,1.f,Sit);
   float Drop=54-88*Guest.Root->GetRelativeScale3D().Z;
   Guest.Root->SetRelativeLocationAndRotation(FVector(Now.Y,GateX,Lower*(Drop+Bob)),FRotator(0,180*Turn,0));
   for(int Side=0;Side<2;Side++){
    Guest.Leg[Side]->SetRelativeRotation(FRotator(87*Lower,0,0));
    Guest.Shin[Side]->SetRelativeRotation(FRotator(-89*Lower,0,0));
    Guest.Arm[Side]->SetRelativeRotation(FRotator(32-8*Lower,0,0));
    Guest.Elbow[Side]->SetRelativeRotation(FRotator(45-12*Lower,0,0));
   }
   Pos=FMath::Lerp(Pos,Deck+FVector(13,GateX+54,16),Sit);
   Rot=FQuat::Slerp(Rot,FQuat::Identity,Sit);
  }
  Bag->SetRelativeLocationAndRotation(Pos,Rot);
 }else if(Carry){
  auto Tr=Traveler->GetRelativeTransform();
  FVector Mid=(Skin.Hands[0]+Skin.Hands[1])*.5;
  Bag->SetRelativeLocationAndRotation(Tr.TransformPosition(Mid),Tr.GetRotation());
 }else{
  Bag->SetRelativeLocationAndRotation(Guest.Cradle(0),Guest.Root->GetRelativeRotation());
 }
}

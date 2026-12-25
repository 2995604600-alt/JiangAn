#include "TownStage.h"
#include "Components/SceneComponent.h"

namespace {
// Room axes: the same swap the street stage uses for ground positions.
FVector Ground(FVector2D P,float Z=0){return FVector(P.Y,P.X,Z);}
}

void ATownStage::ClearUnload()
{
 for(int I=0;I<2;I++)for(int K=0;K<3;K++)Pallet[I][K]->SetVisibility(false);
 if(UnloadShown>=0){
  auto& L=People[UnloadShown];
  L.Relax();
  if(UnloadShown==9)L.Root->SetRelativeLocationAndRotation(FVector(-68,317,0),FRotator(0,153,0));
  else L.Root->SetVisibility(false,true);
  UnloadShown=-1;
 }
}

void ATownStage::UnloadView(int Type,int Buyer,int Moved,int Held,float Give,float Dt)
{
 if(Room!=9||Type<0||Type>2||Buyer<6||Buyer>9||Moved<0||Moved>2)return;
 auto& L=People[Buyer];
 if(Buyer!=UnloadShown){
  ClearUnload();
  UnloadShown=Buyer;
  L.Relax();
  if(Buyer!=9)L.Root->SetVisibility(true,true);
  L.Root->SetRelativeLocationAndRotation(Ground(UnloadBuyer()),FRotator(0,180,0));
 }
 auto Spot=UnloadBuyer();
 bool Near=(Here-Spot).Size()<120;
 AnimateLocal(Buyer,Spot,{},Near,Dt);
 // Reach out while a crate is on its way, and lean in while one is being set down.
 float Reach=(Held>=0&&Near)?1.f:0.f;
 float Take=(Moved>0&&Give<1)?FMath::Sin(PI*Give):0.f;
 float G=FMath::Max(Reach,Take);
 if(G>.01f){
  for(int K=0;K<2;K++){
   L.Arm[K]->SetRelativeRotation(FRotator(34*G,0,(K?-1:1)*12*G));
   L.Elbow[K]->SetRelativeRotation(FRotator(48*G,0,0));
   L.Wrist[K]->SetRelativeRotation(FRotator(10*G,0,0));
  }
  L.Head->SetRelativeRotation(FRotator(-3-6*Take,0,0));
 }
 // Crates ride the launch, so they leave and come back with a ferry shift.
 FVector Deck=Launch->GetRelativeLocation();
 auto Tr=Traveler->GetRelativeTransform();
 FVector Hand=Tr.TransformPosition((Skin.Hands[0]+Skin.Hands[1])*.5+FVector(0,0,-26));
 for(int I=0;I<2;I++){
  auto* Box=Pallet[I][Type];
  FVector Stow=Ground(FVector2D(62+90*I,-288));
  FVector At=Deck+FVector(13,-46+92*I,2);
  if(I<Moved-1)At=Stow;
  else if(I==Moved-1)At=Give>=1?Stow:FMath::Lerp(Hand,Stow,FMath::SmoothStep(0.f,1.f,Give))+FVector(0,0,20*FMath::Sin(PI*Give));
  else if(I==Held)At=Hand;
  Box->SetVisibility(true);
  Box->SetRelativeLocation(At);
 }
}

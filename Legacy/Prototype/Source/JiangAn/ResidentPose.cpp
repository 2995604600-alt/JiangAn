#include "TownStage.h"
#include "Components/SceneComponent.h"

FVector FStreetLocal::Palm(int K) const
{
 FVector P(0,0,-6);
 for(auto* Joint:{Wrist[K],Elbow[K],Arm[K],Chest,Root})P=Joint->GetRelativeTransform().TransformPosition(P);
 return P;
}
FVector FStreetLocal::Cradle(float Lift)
{
 for(int K=0;K<2;K++){
  Arm[K]->SetRelativeRotation(FRotator(31+Lift*8,0,0));
  Elbow[K]->SetRelativeRotation(FRotator(43+Lift*4,0,0));
  Wrist[K]->SetRelativeRotation(FRotator(11-Lift*3,0,K?16:-16));
 }
 Head->SetRelativeRotation(FRotator(-12-6*Lift,0,0));
 return (Palm(0)+Palm(1))*.5;
}
void FStreetLocal::Relax()
{
 Head->SetRelativeRotation(FRotator::ZeroRotator);
 Chest->SetRelativeRotation(FRotator::ZeroRotator);
 for(int K=0;K<2;K++){
  Arm[K]->SetRelativeRotation(FRotator::ZeroRotator);
  Elbow[K]->SetRelativeRotation(FRotator::ZeroRotator);
  Wrist[K]->SetRelativeRotation(FRotator::ZeroRotator);
 }
}
bool ATownStage::CheckJoints()
{
 for(auto& L:People){
  if(L.Head->GetAttachParent()!=L.Chest)return false;
  for(int K=0;K<2;K++){
   if(L.Wrist[K]->GetAttachParent()!=L.Elbow[K]||L.Elbow[K]->GetAttachParent()!=L.Arm[K])return false;
  }
  L.Relax();
  FVector Low=L.Cradle(-2.2f);
  FVector Hold=L.Cradle(0);
  FVector High=L.Cradle(1);
  FVector Local=L.Root->GetRelativeTransform().InverseTransformPosition(Hold);
  double Width=(L.Palm(0)-L.Palm(1)).Size();
  L.Relax();
  if(Width<40||Width>58||Local.X<34||Local.X>55||Local.Z<96||Local.Z>120||Low.Z>=Hold.Z||High.Z<=Hold.Z)return false;
 }
 return true;
}
bool ATownStage::DoughVisible() const{return Dough->IsVisible();}
bool ATownStage::Eating() const{return Scoops[0]->IsVisible()||Scoops[1]->IsVisible();}

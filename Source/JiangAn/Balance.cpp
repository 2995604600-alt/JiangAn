#include "TownStage.h"
#include "Orchard.h"
#include "Components/SceneComponent.h"

void ATownStage::ClearProduce()
{
 Carry=Giving=false;
 Tilt=HandOff=Skin.ReachTime=Skin.LoadKg=0;
 BalanceArm->SetVisibility(false);
 Standard->SetVisibility(false);
 for(auto* Pan:ScalePans)Pan->SetVisibility(false);
 ProduceBox->SetVisibility(false,true);
}
double ATownStage::PanHeightGap() const
{
 return ScalePans[1]->GetRelativeLocation().Z-ScalePans[0]->GetRelativeLocation().Z;
}
bool ATownStage::VisibleBox() const{return ProduceBox->IsVisible();}
void ATownStage::SendBox()
{
 BoxPose=ProduceBox->GetRelativeTransform();
 HandOff=0;Giving=true;Carry=false;
 Farewell();
}
void ATownStage::DisplayProduce(const FOrchard& Shift,float Dt)
{
 bool Weigh=Shift.Stage==EProduce::Weigh;
 bool Order=Shift.Active();
 float Goal=Weigh?FMath::Clamp(float(Shift.Grams()-Shift.Target())/Shift.Unit()*2.65f,-10.f,10.f):Order?-10.f:0.f;
 Tilt=FMath::FInterpTo(Tilt,Goal,Dt,7.6f);
 FQuat BeamRotation=FRotator(0,0,Tilt).Quaternion();
 BalanceArm->SetVisibility(true);
 BalanceArm->SetRelativeRotation(BeamRotation);
 for(int I=0;I<2;I++){
  auto* Pan=ScalePans[I];
  Pan->SetVisibility(true);
  Pan->SetRelativeLocation(FVector(125,278,110)+BeamRotation.RotateVector(FVector(0,I?82:-82,0)));
 }
 Standard->SetVisibility(Order);
 Standard->SetRelativeLocation(ScalePans[0]->GetRelativeLocation()+FVector(0,0,1));
 Standard->SetRelativeScale3D(FVector(1,1,.57+Shift.Target()/1700.));
 if(Giving&&Visitor>=0){
  HandOff+=Dt;
  auto& Customer=People[Visitor];
  float U=FMath::SmoothStep(0.f,.48f,HandOff);
  float Arc=FMath::Sin(PI*U);
  FVector End=Customer.Cradle(Arc)+FVector(0,0,1.2);
  auto Tr=Customer.Root->GetRelativeTransform();

  ProduceBox->SetRelativeLocationAndRotation(FMath::Lerp(BoxPose.GetLocation(),End,U)+FVector(0,0,Arc*11),
      FQuat::Slerp(BoxPose.GetRotation(),Tr.GetRotation()*FRotator(0,180,0).Quaternion(),U));
  return;
 }
 Giving=false;
 bool Show=Order&&Shift.Count>0;
 ProduceBox->SetVisibility(Show);
 if(!Show){ProduceBox->SetVisibility(false,true);return;}
 const FVector2D Offsets[]={{-16,-8},{0,-8},{16,-8},{-9,8},{9,8}};
 for(int F=0;F<3;F++)for(int K=0;K<5;K++){
  auto* Piece=Produce[F][K];
  bool Draw=F==Shift.Fruit()&&K<Shift.Count;
  Piece->SetVisibility(Draw);
  if(!Draw)continue;
  double Size=.74+Shift.Grade[K]*.14;
  Piece->SetRelativeLocation(FVector(Offsets[K].Y,Offsets[K].X,2+8*Size));
  Piece->SetRelativeScale3D(FVector(Size));
 }
 FVector Spot(77,-372+Shift.Fruit()*195,112);
 FQuat Rotation=FQuat::Identity;
 if(Weigh)Spot=ScalePans[1]->GetRelativeLocation()+FVector(0,0,3);
 if(Carry){
  const auto& Tr=Traveler->GetRelativeTransform();
  FVector Center=(Skin.Hands[0]+Skin.Hands[1])*.5+FVector(0,0,1);
  Spot=Tr.TransformPosition(Center);
  Rotation=Tr.GetRotation()*FRotationMatrix::MakeFromYZ(Skin.Hands[1]-Skin.Hands[0],FVector::UpVector).ToQuat();
 }
 ProduceBox->SetRelativeLocationAndRotation(Spot,Rotation);
}

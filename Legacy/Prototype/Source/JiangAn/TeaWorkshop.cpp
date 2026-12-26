#include "TownStage.h"
#include "TeaShift.h"
#include "Components/SceneComponent.h"

void ATownStage::CrossBank(bool East)
{
 if(Room!=(East?9:10))return;
 ClearPier();ClearUnload();
 for(auto* Prop:{Lids[0],Lids[1],Paddle,Leaves[0],Leaves[1],Leaves[2],TeaTray[0],TeaTray[1],TeaTray[2],TeaTins[0],TeaTins[1]})Prop->SetVisibility(false);
 InspectedTin=-1;SniffTime=0;
 Skin.Roasting=false;Skin.RoastBlend=0;TeaZoom=0;
 People[East?9:2].Root->SetVisibility(false,true);
 Interior[Room]->SetVisibility(false);
 Room=East?10:9;
 Interior[Room]->SetVisibility(true);
 auto& Host=People[East?2:9];
 Host.Relax();Host.Root->SetVisibility(true,true);
 Host.Root->SetRelativeLocationAndRotation(East?FVector(175,333,0):FVector(-68,317,0),FRotator(0,153,0));
 Path.Reset();Here={0,-191};Heading=0;
}
bool ATownStage::ServingTea() const
{
 for(auto* V:TeaTray)if(V->IsVisible())return true;
 return false;
}
int ATownStage::TinCount() const
{
 return int(TeaTins[0]->IsVisible())+int(TeaTins[1]->IsVisible());
}
bool ATownStage::OpenTin() const
{
 if(InspectedTin<0||!Lids[InspectedTin]->IsVisible())return false;
 auto Top=TeaTins[InspectedTin]->GetRelativeTransform().TransformPosition(FVector(0,0,25));
 return (Lids[InspectedTin]->GetRelativeLocation()-Top).Size()>18;
}
bool ATownStage::Sniffing() const
{
 return InspectedTin>=0&&TeaTins[InspectedTin]->IsVisible()&&TeaTins[InspectedTin]->GetRelativeLocation().Z>108;
}
double ATownStage::PaddleError() const
{
 if(!Paddle->IsVisible()||(!Leaves[0]->IsVisible()&&!Leaves[1]->IsVisible()&&!Leaves[2]->IsVisible()))return -1;
 return (Paddle->GetRelativeLocation()-Traveler->GetRelativeTransform().TransformPosition(Skin.Grip)).Size();
}
void ATownStage::AtTea(const FTeaShift& J,float Dt)
{
 bool Hot=J.Stage==ETeaStep::Roast;
 auto Body=Traveler->GetRelativeTransform();
 for(int I=0;I<3;I++){
  auto* Tray=TeaTray[I];
  bool Hold=I==J.Variety()&&Carry;
  Tray->SetVisibility(Hold);
  if(Hold)Tray->SetRelativeLocationAndRotation(Body.TransformPosition((Skin.Hands[0]+Skin.Hands[1])*.5),Body.GetRotation());
 }
 // The customer follows the counter while the player works, then inspects each tin.
 int Last=J.Round-1;
 if(Last!=InspectedTin){InspectedTin=Last;SniffTime=0;}
 auto& Host=People[2];
 bool Check=Last>=0&&SniffTime<2.24f;
 bool AtFire=Hot||J.Stage==ETeaStep::Carry;
 double Goal=Check?315+48*Last:J.Stage==ETeaStep::Pack?315+48*J.Round:AtFire?205.:315+68*FMath::Sin(Time*.89f);
 double Before=Host.Root->GetRelativeLocation().Y;
 double Now=FMath::FInterpConstantTo(Before,Goal,double(Dt),130.);
 FVector2D Pos(Now,162);
 AnimateLocal(2,Pos,{Now-Before,0},true,Dt);
 if(Check&&FMath::Abs(Now-Goal)<1.)SniffTime+=Dt;
 float Up=Check?FMath::SmoothStep(.31f,1.02f,SniffTime)*(1.f-FMath::SmoothStep(1.51f,2.12f,SniffTime)):0.f;
 if(Check&&SniffTime>0){
  float Lean=FMath::SmoothStep(0.f,.3f,SniffTime)*(1-FMath::SmoothStep(1.95f,2.24f,SniffTime));
  Host.Root->SetRelativeRotation(FMath::RInterpConstantTo(Host.Root->GetRelativeRotation(),FRotator(0,180,0),Dt,535.f));
  Host.Chest->SetRelativeRotation(FRotator(-7*Lean,0,0));
  Host.Head->SetRelativeRotation(FRotator(-6*Lean+4*Up*FMath::Sin(15*SniffTime),24*Lean,0));
  Host.Arm[1]->SetRelativeRotation(FRotator(Lean*43+Up*32,0,-17*Up));
  Host.Elbow[1]->SetRelativeRotation(FRotator(31*Lean+51*Up,0,0));
  Host.Wrist[1]->SetRelativeRotation(FRotator(-23*Up,0,23*Up));
  float Remove=FMath::SmoothStep(.46f,1.05f,SniffTime)*(1-FMath::SmoothStep(1.48f,1.98f,SniffTime));
  Host.Arm[0]->SetRelativeRotation(FRotator(54*Lean+7*Up,0,42*Lean-37*Remove));
  Host.Elbow[0]->SetRelativeRotation(FRotator(63*Lean+7*Up,0,0));
  Host.Wrist[0]->SetRelativeRotation(FRotator(-34*Lean,0,-18*Lean));
 }else{
  Host.Chest->SetRelativeRotation(FRotator::ZeroRotator);
  if(AtFire&&FMath::Abs(Now-Goal)<1.){
   Host.Head->SetRelativeRotation(FRotator(-9,13,0));
   Host.Arm[0]->SetRelativeRotation(FRotator(42+12*FMath::Sin(2.7f*Time),0,8));
   Host.Elbow[0]->SetRelativeRotation(FRotator(45-12*FMath::Sin(2.7f*Time),0,0));
  }
 }
 for(int I=0;I<2;I++){
  TeaTins[I]->SetVisibility(I<J.Round);
  TeaTins[I]->SetRelativeScale3D(FVector(.68));
  float Mix=I==Last?FMath::SmoothStep(0.f,.58f,Up):0.f;
  auto Rest=FVector(106,291+I*48,91);
  auto Hand=Host.Palm(1)+FVector(-2,-4,-9);
  Hand.Z=FMath::Max(91.,Hand.Z);
  TeaTins[I]->SetRelativeLocationAndRotation(FMath::Lerp(Rest,Hand,Mix),FRotator(0,0,9*Up*Mix));
  float Separate=I==Last&&Check?FMath::SmoothStep(.5f,.97f,SniffTime)*(1-FMath::SmoothStep(1.51f,1.92f,SniffTime)):0.f;
  auto LidAt=TeaTins[I]->GetRelativeTransform();
  auto Top=LidAt.TransformPosition(FVector(0,0,25));
  auto To=Host.Palm(0)+FVector(-3,0,-2);
  LidAt.SetLocation(FMath::Lerp(Top,To,Separate)+FVector(0,0,12*FMath::Sin(PI*Separate)));
  LidAt.SetRotation(FQuat::Slerp(LidAt.GetRotation(),FRotator(8,0,-27).Quaternion(),Separate));
  Lids[I]->SetVisibility(I<J.Round);Lids[I]->SetRelativeTransform(LidAt);
 }
 for(int I=0;I<3;I++)Leaves[I]->SetVisibility(Hot&&I==J.Variety());
 Paddle->SetVisibility(Hot);
 if(!Hot)return;
 float Cycle=Time*6.69f;
 float Scoop=FMath::Square(FMath::Max(0.f,FMath::Sin(Cycle-.72f)));
 float Sweep=FMath::Cos(Cycle);
 FVector Grip=Body.TransformPosition(Skin.Grip);
 FVector Tip(54+14*FMath::Sin(Cycle),90+21*Sweep,94+11*Scoop);
 Paddle->SetRelativeLocationAndRotation(Grip,(Tip-Grip).Rotation());
 Paddle->SetRelativeScale3D(FVector((Tip-Grip).Size()/42.,1,1));
 Leaves[J.Variety()]->SetRelativeLocationAndRotation(FVector(54+3*FMath::Sin(Cycle),90+5*Sweep,89+11*Scoop),FRotator(4*Scoop,Time*74,12*Scoop));
 float Shrink=1.f-J.Heat*.0025f;
 Leaves[J.Variety()]->SetRelativeScale3D(FVector(Shrink,Shrink,1.));
}

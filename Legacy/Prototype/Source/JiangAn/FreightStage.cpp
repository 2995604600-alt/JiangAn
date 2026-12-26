#include "TownStage.h"
#include "Freight.h"
#include "ProceduralMeshComponent.h"
#include "Components/SceneComponent.h"

void ATownStage::EastRoom(int Next)
{
 if(!((Room==11&&(Next==10||Next==12||Next==13||Next==14))||((Room==10||Room==12||Room==13||Room==14||Room==15)&&Next==11)))return;
 EndInterview();ClearUnload();
 if(Room==14){
  HandleTool->SetVisibility(false);SelectedBolt->SetVisibility(false);
  for(auto* Part:Seated)Part->SetVisibility(false);
  FitZoom=Skin.FitAlpha=Skin.PullForce=0;
 }
 if(Room==13){
  Skin.Surface->SetVisibility(true);PipeCursor->SetVisibility(false);
  for(int I=0;I<9;I++)for(auto* Part:{PipeLED[I],PipeTiles[I][0],PipeTiles[I][1]})Part->SetVisibility(false);
 }
 for(auto* C:{Bridge,Trolley,Cable,Magnet,Landing,Lever,Lids[0],Lids[1],TeaTins[0],TeaTins[1],Paddle})C->SetVisibility(false);
 for(int I=0;I<3;I++){
  TeaTray[I]->SetVisibility(false);Leaves[I]->SetVisibility(false);
  for(int K=0;K<2;K++)Pallet[K][I]->SetVisibility(false);
 }
 for(int Who:{2,4,5}){
  People[Who].Relax();People[Who].Root->SetVisibility(false,true);
  for(int K=0;K<2;K++){
   People[Who].Leg[K]->SetRelativeRotation(FRotator::ZeroRotator);
   People[Who].Shin[K]->SetRelativeRotation(FRotator::ZeroRotator);
  }
 }
 Tender->SetVisibility(Next==11);
 Park={-365,153};ParkHeight=184;
 Interior[Room]->SetVisibility(false);
 int From=Room;Room=Next;Interior[Next]->SetVisibility(true);
 Path.Reset();Carry=false;Skin.LoadKg=0;Heading=0;
 InspectedTin=-1;SniffTime=TeaZoom=Skin.RoastBlend=Skin.DriveBlend=0;
 Skin.Roasting=Skin.Driving=false;Skin.Joystick=FVector2D::ZeroVector;
 if(Next==11){
  Here=FVector2D(From==10?-412:From==13?0:From==14?916:412,59);Heading=180;EastTalk=0;
  for(int K=0;K<2;K++){
   People[K+4].Root->SetVisibility(true,true);
   AnimateLocal(K+4,Stroll[K],{},true,0);
  }
 }else if(Next==14){
  Here={-20,-170};EastTalk=0;
  People[4].Root->SetRelativeLocationAndRotation(FVector(91,-214,0),FRotator(0,149,0));
  People[4].Root->SetVisibility(true,true);
 }else if(Next==13){
  Here={0,-180};
  People[4].Root->SetRelativeLocationAndRotation(FVector(69,-277,0),FRotator(0,144,0));
  People[4].Root->SetVisibility(true,true);
 }else{
  Here=Next==10?FVector2D(0,-191):FVector2D(-82,-230);
  auto& Host=People[Next==10?2:5];
  Host.Root->SetRelativeLocationAndRotation(Next==10?FVector(175,333,0):FVector(160,36,0),FRotator(0,172,0));
  Host.Root->SetVisibility(true,true);
 }
}
int ATownStage::EastFriend() const
{
 if(Room!=11)return -1;
 double A=(Stroll[0]-Here).Size(),B=(Stroll[1]-Here).Size();
 return FMath::Min(A,B)<156?(A<B?4:5):-1;
}
void ATownStage::QuayWalk(float Dt)
{
 EastTime+=Dt;
 Tender->SetRelativeLocationAndRotation(FVector(-501,384+7*FMath::Sin(EastTime*.99f),-75+3*FMath::Sin(2.1f*Time)),FRotator(.63*FMath::Sin(1.8f*Time),0,1.38*FMath::Sin(1.55f*Time)));
 EastTalk=FMath::Max(0.f,EastTalk-Dt);
 for(int K=0;K<2;K++){
  auto& Pt=Stroll[K];
  auto Was=Pt;
  auto Offset=Pt-Here;
  bool Near=Offset.Size()<110||(EastTalk>0&&EastFriend()==4+K);
  double A=EastTime*(K?.39:.26)+K*.69;
  FVector2D Goal(491*FMath::Sin(A),K?-147+38*FMath::Cos(A*2):-5+42*FMath::Sin(A*2));
  if(Offset.Size()<62){
   FVector2D Dir=Offset.IsNearlyZero()?FVector2D(1,0):Offset.GetSafeNormal();
   auto Away=Pt+Dir*Dt*147;
   if(Clear(Away))Pt=Away;
  }else if(!Near)Pt=FMath::Vector2DInterpConstantTo(Pt,Goal,Dt,K?169:103);
  AnimateLocal(K+4,Pt,Pt-Was,Near,Dt);
  if(Near&&EastTalk>0){
   auto& Neighbor=People[K+4];
   Neighbor.Arm[1]->SetRelativeRotation(FRotator(34,0,-16));
   Neighbor.Elbow[1]->SetRelativeRotation(FRotator(91+18*FMath::Sin(Time*8),0,0));
   Neighbor.Head->SetRelativeRotation(FRotator(4*FMath::Sin(Time*5),6,0));
  }
 }
}
bool ATownStage::Hoisting(int I) const
{
 if(I<0||I>1)return false;
 for(auto* Box:Pallet[I])if(Box->IsVisible()&&Box->GetRelativeLocation().Z>80)return true;
 return false;
}
double ATownStage::LeverError() const
{
 if(!Lever->IsVisible())return -1;
 auto Tip=Lever->GetRelativeTransform().TransformPosition(FVector(0,0,20));
 return (Tip-Traveler->GetRelativeTransform().TransformPosition(Skin.Grip)).Size();
}
void ATownStage::FreightView(const FFreight& J,float Dt)
{
 bool Working=J.Active();
 auto Point=[](FVector2D P,double H){return FVector(P.Y,P.X,H);};
 if(Working){
  Park=J.Rail;ParkHeight=J.Z;
 }else{
  ParkHeight=FMath::FInterpConstantTo(ParkHeight,184.f,Dt,251.f);
  if(ParkHeight>166)Park=FMath::Vector2DInterpConstantTo(Park,FVector2D(-365,153),Dt,326.);
 }
 FVector2D Crane=Park;
 FVector2D At=Working?J.Hook():Crane;
 float Z=ParkHeight;
 for(auto* C:{Bridge,Trolley,Cable,Magnet,Lever})C->SetVisibility(true);
 Bridge->SetRelativeLocation(FVector(Crane.Y,0,320));
 Trolley->SetRelativeLocation(Point(Crane,320));
 FVector Line=Point(Crane,304)-Point(At,Z+22);
 Cable->SetRelativeLocationAndRotation(Point(At,Z+22),FQuat::FindBetweenNormals(FVector::UpVector,Line.GetSafeNormal()));
 Cable->SetRelativeScale3D(FVector(1,1,Line.Size()));
 Magnet->SetRelativeLocation(Point(At,Z));
 Landing->SetVisibility(Working);
 Landing->SetRelativeLocation(Point(At,20));
 for(int I=0;I<2;I++)for(int K=0;K<3;K++){
  auto* Box=Pallet[I][K];
  Box->SetVisibility(K==J.Type);
  bool Hanging=J.Loaded&&I==J.Count;
  bool Done=I<J.Count;
  auto Place=Done?J.Pad(true,J.Lane(I)):J.Pad(false,I);
  Box->SetRelativeLocation(Hanging?Point(At,Z-62):Point(Place,Done?15:3));
 }
 FVector Base(-158,14,92);
 FVector End=FMath::Lerp(Base+FVector(0,0,22),Traveler->GetRelativeTransform().TransformPosition(Skin.Grip),Skin.DriveBlend);
 auto Span=End-Base;
 Lever->SetRelativeLocationAndRotation(Base,FQuat::FindBetweenNormals(FVector::UpVector,Span.GetSafeNormal()));
 Lever->SetRelativeScale3D(FVector(1,1,FMath::Max(.05,Span.Size()/20)));
 auto& Worker=People[5];
 auto Prev=Worker.Root->GetRelativeLocation().Y;
 auto Now=FMath::FInterpConstantTo(Prev,Working?(J.Loaded?170.:-170.):145.+46.*FMath::Sin(Time*1.5f),double(Dt),133.);
 AnimateLocal(5,{Now,263},{Now-Prev,0},true,Dt);
 if(Working){
  int K=J.Loaded?0:1;
  Worker.Arm[K]->SetRelativeRotation(FRotator(53,0,K?-49:49));
  Worker.Elbow[K]->SetRelativeRotation(FRotator(44+19*FMath::Sin(Time*4),0,0));
  Worker.Head->SetRelativeRotation(FRotator(9,J.Loaded?-36:36,0));
 }
}

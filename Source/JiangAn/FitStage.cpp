#include "TownStage.h"
#include "Fitting.h"
#include "Camera/CameraActor.h"
#include "Components/SceneComponent.h"
#include "Math/RotationMatrix.h"

// Solve in the same component frame as CPU skinning. Reach the palm centre
// through the shoulder and elbow without scaling either forearm or wrist.
void FTravelerSkin::ReachSocket(int Side,FVector* Origins,FQuat* Orient,FVector* Offsets,double Bias)
{
 int Upper=5+Side*6,Lower=Upper+1,Palm=Lower+1;
 FVector Ground(0,0,Bias);
 FVector Root=Origins[Upper]+Ground;
 FVector Pad=Rest[Palm];
 FVector Arm=Rest[Lower]-Rest[Upper],Fore=Pad-Rest[Lower];
 double A=Arm.Size(),B=Fore.Size();
 FVector D=SocketGoal[Side]-Root;
 double Dist=FMath::Clamp(D.Size(),FMath::Abs(A-B)+.01,A+B-.01);
 FVector Axis=D.GetSafeNormal();
 FVector Pole(-.13,Side?1.:-1.,-1.7);
 FVector Out=(Pole-Axis*FVector::DotProduct(Axis,Pole)).GetSafeNormal();
 double Along=(A*A+Dist*Dist-B*B)/(2.*Dist);
 FVector Mid=Root+Axis*Along+Out*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
 FQuat First=FQuat::FindBetweenNormals(Arm/A,(Mid-Root).GetSafeNormal());
 FQuat Second=FQuat::FindBetweenNormals(Fore/B,(Root+Axis*Dist-Mid).GetSafeNormal());
 // Twist around the forearm's centre line to wrap the fingers over the handle.
 FVector Line=(Root+Axis*Dist-Mid).GetSafeNormal();
 Second=FQuat(Line,Side?.49-.87*PullForce:-.38)*Second;
 Orient[Upper]=FQuat::Slerp(Orient[Upper],First,FitAlpha).GetNormalized();
 Orient[Lower]=FQuat::Slerp(Orient[Lower],Second,FitAlpha).GetNormalized();
 Orient[Palm]=FQuat::Slerp(Orient[Palm],Second,FitAlpha).GetNormalized();
 Offsets[Upper]=Root-Orient[Upper].RotateVector(Rest[Upper]);
 FVector Joint=Root+Orient[Upper].RotateVector(Arm);
 Offsets[Lower]=Joint-Orient[Lower].RotateVector(Rest[Lower]);
 FVector Wrist=Joint+Orient[Lower].RotateVector(Rest[Palm]-Rest[Lower]);
 Offsets[Palm]=Wrist-Orient[Palm].RotateVector(Rest[Palm]);
}

void ATownStage::FitMachine(const FFitting& Job,float Dt)
{
 if(Room!=14)return;
 bool Station=Job.Active()&&Job.Step!=ESocketStep::Walk;
 Skin.FitAlpha=FMath::FInterpConstantTo(Skin.FitAlpha,Station?1.f:0.f,Dt,3.2f);
 FitZoom=FMath::FInterpConstantTo(FitZoom,Station?1.f:0.f,Dt,2.1f);
 if(Station)FaceWork(0);
 auto& Mentor=People[4];
 auto Facing=Station?FRotator(0,99,0):FRotator(0,149,0);
 Mentor.Root->SetRelativeRotation(FMath::RInterpConstantTo(Mentor.Root->GetRelativeRotation(),Facing,Dt,126));
 SelectedBolt->SetVisibility(Station&&Job.Done<4);
 SelectedBolt->SetRelativeLocation(Seated[Job.Next()]->GetRelativeLocation()+FVector(Job.Socket>=0?-6:1,0,0));
 SelectedBolt->SetRelativeScale3D(FVector(1+.058*FMath::Sin(Time*8.2)));
 for(int I=0;I<4;I++)Seated[I]->SetVisibility(Job.Lit(I));
 HandleTool->SetVisibility(Station||Skin.FitAlpha>0);
 if(!Station)return;
 if(Job.Step==ESocketStep::Select||Job.Step==ESocketStep::Inspect){
  if(Job.Last<0){
   RatchetStart=FVector(61,4,110);StartAngle=-19;
  }else if(Job.Step==ESocketStep::Inspect){
   float U=FMath::SmoothStep(.13f,.62f,Job.Elapsed);
   auto From=Seated[Job.Last]->GetRelativeLocation()-FVector(2+13*FMath::SmoothStep(0.f,.24f,Job.Elapsed),0,0);
   RatchetStart=FMath::Lerp(From,FVector(56,6,95),U);
   StartAngle=FMath::Lerp(-62.f+1.23f*Job.Force,6.f,U);
  }else{
   RatchetStart=Seated[Job.Last]->GetRelativeLocation()-FVector(2+13*FMath::SmoothStep(0.f,.24f,Job.Elapsed),0,0);
   StartAngle=-62+1.23f*Job.Force;
  }
  HandleTool->SetRelativeLocationAndRotation(RatchetStart,FRotator(0,0,StartAngle));
 }else if(Job.Socket>=0){
  float U=Job.Step==ESocketStep::Attach?FMath::SmoothStep(0.f,.44f,Job.Elapsed):1.f;
  FVector End=Seated[Job.Socket]->GetRelativeLocation()-FVector(2,0,0);
  FVector Pivot=FMath::Lerp(RatchetStart,End,U)-FVector(9*FMath::Sin(PI*U),0,0);
  float Roll=FMath::Lerp(StartAngle,-62.f+1.23f*Job.Force,U);
  HandleTool->SetRelativeLocationAndRotation(Pivot,FRotator(0,0,Roll));
 }
 Skin.PullForce=Job.Force*.01f;
 FVector Base(22,-20,0);
 Skin.SocketGoal[0]=FVector(62,-40,119)-Base;
 Skin.SocketGoal[1]=HandleTool->GetRelativeTransform().TransformPosition(FVector(-10,19,0))-Base;
}

void ATownStage::FitView(float Dt)
{
 if(Room!=14||FitZoom<=0)return;
 float T=FMath::SmoothStep(0.f,1.f,FitZoom);
 auto View=FMath::Lerp(FRotator(-32,0,0),FRotator(-9,-47,0),T);
 FVector Center=FMath::Lerp(FVector(-46,0,76),FVector(58,-5,118),T);
 Rig->SetActorLocationAndRotation(Center-View.Vector()*FMath::Lerp(1930.,442.,double(T)),View);
}
double ATownStage::FitDeviation() const
{
 if(Room!=14||!HandleTool->IsVisible()||Skin.FitAlpha<.999f)return -1.;
 auto Pose=Traveler->GetRelativeTransform();
 auto Grip=HandleTool->GetRelativeTransform().TransformPosition(FVector(-10,19,0));
 return FMath::Max((Pose.TransformPosition(Skin.Hands[1])-Grip).Size(),(Pose.TransformPosition(Skin.Hands[0])-FVector(62,-40,119)).Size());
}
double ATownStage::FitTurn() const{return HandleTool->GetRelativeRotation().Roll;}

#include "TownStage.h"
#include "Components/SceneComponent.h"

// The two booths use the street actors. Their outdoor routes remain in People.
void ATownStage::ClearKitchen()
{
 for(auto& Place:Seat){
  if(Place.Guest>=0){
   auto& Diner=People[Place.Guest];
   Diner.Chest->SetRelativeRotation(FRotator::ZeroRotator);
   Diner.Root->SetVisibility(false,true);
  }
  Place=FSeat{};
 }
 for(auto* Spoon:Scoops)Spoon->SetVisibility(false);
 Skin.FoldTime=0;
 for(auto* Bowl:Bowls)Bowl->SetVisibility(false);
 for(auto* Vapor:Steam)Vapor->SetVisibility(false);
 Ladle->SetVisibility(false);Dough->SetVisibility(false);
 WaitingGuest=-1;AtKettle=false;SteamHeat=Toss=VaporPhase=0;
 StreetTurn=TableTurns=0;StreetDelay=.45f;Carry=false;Skin.Stir=0;
}
void ATownStage::Dish(int Guest,bool Carrying,bool AtPot,float Heat)
{
 WaitingGuest=Guest;
 Carry=Carrying;
 if(AtPot&&!AtKettle)Toss=.45f;
 AtKettle=AtPot;SteamHeat=Heat;
 if(Guest<0&&Seat[1].Guest>=0&&Seat[1].TimeLeft<0)Seat[1].Leaving=true;
}
void ATownStage::Served()
{
 if(SeatedGuest()<0)return;
 Seat[1].TimeLeft=2.9f;
 WaitingGuest=-1;Carry=false;Bowls[2]->SetVisibility(false);
 ShowMood(3.4f);
}

void ATownStage::Dine(float Dt,int Hour)
{
 // Left table cycles independently of the player's orders until the lunch close.
 StreetDelay-=Dt;
 for(int K=0;K<2;K++){
  Scoops[K]->SetVisibility(false);
  auto& Place=Seat[K];
  bool Customer=K!=0;
  if(Place.Guest<0){
   int Who=Customer?WaitingGuest:Hour<14&&StreetDelay<=0?7+(Hour+StreetTurn)%3:-1;
   if(Who<0)continue;
   Place=FSeat{};Place.Guest=Who;
   People[Who].Root->SetVisibility(true,true);
  }
  int Id=Place.Guest;
  auto& Human=People[Id];
  float Old=Place.Arrival;
  Place.Arrival=FMath::Clamp(Old+Dt*(Place.Leaving?-1:1)*(Customer?.336f:.388f),0.f,1.f);
  auto Position=[&](float T){
   float Side=Customer?1:-1;
   float StopY=Customer?-36:-143;
   float U=FMath::Min(T/.62f,1.f);
   float V=FMath::Clamp((T-.62f)/.24f,0.f,1.f);
   return FVector2D(Side*(44+401*U),-338+(Customer?161:81)*U+(StopY+(Customer?177:257))*V);
  };
  FVector2D P=Position(Place.Arrival);
  AnimateLocal(Id,P,P-Position(Old),true,Dt);
  float Sit=FMath::SmoothStep(.86f,1.f,Place.Arrival);
  if(Sit>0){
   bool Dining=Place.TimeLeft>0&&(!Customer||Place.TimeLeft<=2.43f);
   float Bite=Dining?.5f+.5f*FMath::Sin(Time*3.21f+Id):0;
   float SeatZ=50-Human.Root->GetRelativeScale3D().Z*88;
   Human.Root->SetRelativeLocation(FVector(P.Y,P.X,Sit*SeatZ));
   Human.Root->SetRelativeRotation(FMath::RInterpConstantTo(Human.Root->GetRelativeRotation(),FRotator(0,Customer?-90:90,0),Dt,546));
   Human.Chest->SetRelativeRotation(FRotator(-Sit*(6+Bite*7),0,0));
   for(int J=0;J<2;J++){
    Human.Leg[J]->SetRelativeRotation(FRotator(Sit*88,0,0));
    Human.Shin[J]->SetRelativeRotation(FRotator(-Sit*86,0,0));
    Human.Arm[J]->SetRelativeRotation(FRotator(Sit*(Dining?(J?51-Bite*23:36):24),0,0));
    Human.Elbow[J]->SetRelativeRotation(FRotator(Sit*(Dining?(J?43+Bite*75:42):24),0,0));
    Human.Wrist[J]->SetRelativeRotation(FRotator(Sit*(J?5-Bite*18:4),0,0));
   }
   Human.Head->SetRelativeRotation(FRotator(-Sit*(9+Bite*5),0,0));
   if(Dining&&Sit>.99f){
    FVector Palm=Human.Palm(1);
    FVector Bowl(Customer?-36:-143,Customer?379:-379,96);
    auto LocalMouth=Human.Head->GetRelativeTransform().TransformPosition(FVector(14,0,6));
    FVector Mouth=Human.Root->GetRelativeTransform().TransformPosition(Human.Chest->GetRelativeTransform().TransformPosition(LocalMouth));
    FVector Tip=FMath::Lerp(Bowl,Mouth,FMath::SmoothStep(0.f,1.f,Bite));
    FVector Shaft=Palm-Tip;
    Scoops[K]->SetVisibility(true);
    Scoops[K]->SetRelativeLocationAndRotation(Tip,FRotationMatrix::MakeFromZ(Shaft).ToQuat());
    Scoops[K]->SetRelativeScale3D(FVector(1,1,FMath::Max(.6,Shaft.Size()/23.)));
   }
  }else Human.Chest->SetRelativeRotation(FRotator::ZeroRotator);
  if(!Customer&&Place.Arrival>=1&&Place.TimeLeft<0)Place.TimeLeft=5.6f+Id%3;
  if(Place.TimeLeft>0){
   Place.TimeLeft=FMath::Max(0.f,Place.TimeLeft-Dt);
   if(Place.TimeLeft==0)Place.Leaving=true;
  }
  Bowls[K]->SetVisibility(Place.TimeLeft>0);
  if(Place.TimeLeft>0){
   FVector Target(Customer?-36:-143,Customer?379:-379,82);
   FQuat Facing=FRotator(0,Customer?90:-90,0).Quaternion();
   // Transfer the tray from the last hand position, setting it down before the first bite.
   if(Customer&&Place.TimeLeft>2.43f){
    float T=FMath::SmoothStep(0.f,.47f,2.9f-Place.TimeLeft);
    Target=FMath::Lerp(Bowls[2]->GetRelativeLocation(),Target,T)+FVector(0,0,24*T*(1-T));
    Facing=FQuat::Slerp(Bowls[2]->GetRelativeRotation().Quaternion(),Facing,T);
   }
   Bowls[K]->SetRelativeLocationAndRotation(Target,Facing);
  }
  if(Place.Leaving&&Place.Arrival<=0){
   Human.Root->SetVisibility(false,true);
   Human.Chest->SetRelativeRotation(FRotator::ZeroRotator);
   Place=FSeat{};
   if(!Customer){StreetDelay=2.3f;StreetTurn++;}
   else TableTurns++;
  }
 }
 Bowls[2]->SetVisibility(Carry);
 if(Carry){
  const auto& Tr=Traveler->GetRelativeTransform();
  FVector Span=Skin.Hands[1]-Skin.Hands[0];
  FVector Center=(Skin.Hands[0]+Skin.Hands[1])*.5+FVector(0,0,1.7);
  Bowls[2]->SetRelativeLocationAndRotation(Tr.TransformPosition(Center),Tr.GetRotation()*FRotationMatrix::MakeFromYZ(Span,FVector::UpVector).ToQuat());
  Bowls[2]->SetRelativeScale3D(FVector(1,FMath::Clamp((Span.Size()-1)/51.,.8,1.13),1));
 }
 // Stirring spoon points from the right palm into the stock. A dumpling drops into the pot.
 Ladle->SetVisibility(AtKettle);
 if(AtKettle){
  FVector Palm=Traveler->GetRelativeTransform().TransformPosition(Skin.Grip);
  FVector Tip(109+7*FMath::Cos(Time*4.35f),-104+15*FMath::Sin(Time*4.35f),151);
  FVector Shaft=Palm-Tip;
  Ladle->SetRelativeLocationAndRotation(Tip+Shaft*.43,FRotationMatrix::MakeFromZ(Shaft).ToQuat());
  Ladle->SetRelativeScale3D(FVector(1,1,FMath::Max(.25,Shaft.Size()/74.)));
 }
 Toss=FMath::Max(0.f,Toss-Dt);
 bool Fold=Skin.FoldTime>.075f&&Skin.FoldTime<.63f;
 Dough->SetVisibility((Toss>0&&AtKettle)||Fold);
 if(Fold){
  FVector Center=(Skin.Hands[0]+Skin.Hands[1])*.5;
  Dough->SetRelativeLocation(Traveler->GetRelativeTransform().TransformPosition(Center));
 }
 if(Toss>0){
  float U=1-Toss/.45f;
  FVector Palm=Traveler->GetRelativeTransform().TransformPosition(Skin.Hands[0]);
  Dough->SetRelativeLocation(FMath::Lerp(Palm,FVector(114,-115,149),U)+FVector(0,0,4*U*(1-U)*64));
 }
 VaporPhase=FMath::Fmod(VaporPhase+Dt*(.41f+SteamHeat*.55f),1.f);
 for(int K=0;K<6;K++){
  float U=FMath::Fmod(VaporPhase+K*.173f,1.f);
  float Radius=FMath::Sin(U*PI)*(.26f+SteamHeat*.47f);
  Steam[K]->SetVisibility(Hour<14&&U>.045&&U<.95);
  Steam[K]->SetRelativeLocation(FVector(122+18*FMath::Cos(K*2.4f),-104+22*FMath::Sin(K*2.4f+U),152+U*(36+SteamHeat*43)));
  Steam[K]->SetRelativeRotation(FRotator(0,Time*87+K*30,0));
  Steam[K]->SetRelativeScale3D(FVector(Radius,Radius,.31f+Radius*.65f));
 }
}

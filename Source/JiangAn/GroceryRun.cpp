#include "TownStage.h"
#include "Orchard.h"
#include "Components/SceneComponent.h"

// A short-lived street scene for the latest completed shift. Cash and relationships
// have already been committed by Deliver. Replaying or leaving the scene cannot pay again.
void ATownStage::StowBoxes()
{
 for(auto* Box:Boxes)if(Box)Box->SetVisibility(false,true);
}
int ATownStage::ShownOrders() const
{
 int N=0;
 for(auto* Box:Boxes)if(Box->IsVisible())N++;
 return N;
}
void ATownStage::RememberBuyers(const FOrchard& Shift)
{
 if(Shift.Active()||Shift.Round!=3)return;
 StowBoxes();
 for(int I=0;I<6;I++){Purchases[I]=0;Returning[I]=0;}
 LastDelivery=Shift.Day*24+Shift.Hour+2;
 BonusMask=Shift.Happy;
 const FVector2D Sites[]={{-16,-8},{0,-8},{16,-8},{-9,8},{9,8}};
 for(int K=0;K<3;K++){
  int Id=Shift.Buyer[K];
  Purchases[Id]=K+1;Returning[Id]=10+Id;
  People[Id].Schedule=-1;
  for(int I=0;I<5;I++){
   double Size=I<Shift.Sold[K]?.74+Shift.Sizes[K][I]*.14:0;
   Packed[K][I]->SetRelativeLocation(FVector(Sites[I].Y,Sites[I].X,2+8*Size));
   Packed[K][I]->SetRelativeScale3D(FVector(Size));
  }
 }
}
void ATownStage::CheckOrders(int Day,int Hour)
{
 if(!LastDelivery)return;
 int Elapsed=Day*24+Hour-LastDelivery;
 if(Elapsed>=0&&Elapsed<3)return;
 for(int I=0;I<6;I++){Purchases[I]=0;Returning[I]=0;}
 LastDelivery=0;StowBoxes();
}
bool ATownStage::HasOrder(int Person) const
{
 return Person>=0&&Person<6&&Purchases[Person]>0&&Returning[Person]>0;
}
FString ATownStage::GroceryReply(int Person) const
{
 if(Person<0||Person>=6||Purchases[Person]==0)return {};
 const TCHAR* Goods[]={TEXT("蜜橘"),TEXT("香梨"),TEXT("苹果")};
 const TCHAR* Reason[]={TEXT("船上正缺水果"),TEXT("住客们有口福了"),TEXT("留两颗给后厨"),TEXT("正好给工友分分"),TEXT("孩子肯定喜欢"),TEXT("跑完这趟就吃")};
 return FString::Printf(TEXT("%s%s，%s。"),Goods[Purchases[Person]-1],BonusMask&(1<<Person)?TEXT("称得真准"):TEXT("收到了"),Reason[Person]);
}
void ATownStage::CarryGroceries(int Id,float Dt)
{
 auto& Human=People[Id];
 auto* Box=Boxes[Purchases[Id]-1];
 float& Until=Returning[Id];
 // Continue until home. A greeting pauses the walk, and a blocked route is replanned.
 float Distance=(Human.Pos-Door(Id)).Size();
 if(Until>1.f||Distance<170)Until=FMath::Max(0.f,Until-Dt);
 float Lower=FMath::SmoothStep(0.f,1.f,1-Until);
 FVector Grip=Human.Cradle(-2.2f*Lower)+FVector(0,0,1.2);
 auto Tr=Human.Root->GetRelativeTransform();
 Box->SetRelativeLocationAndRotation(Grip,Tr.GetRotation());
 Box->SetVisibility(Until>0);
 for(auto* Piece:Packed[Purchases[Id]-1])Piece->SetVisibility(Until>0&&Piece->GetRelativeScale3D().X>.01);
}

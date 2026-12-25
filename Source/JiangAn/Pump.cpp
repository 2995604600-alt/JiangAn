#include "Pump.h"
#include "TownStage.h"
#include "Camera/CameraActor.h"
#include "ProceduralMeshComponent.h"

int FPumpBoard::Ports(int I,int Angle) const
{
 int Code=(Bent[I]?3:5)<<(Angle&3);
 return (Code|Code>>4)&15;
}
void FPumpBoard::Arrange(const FLife& L)
{
 *this=FPumpBoard{};
 Day=L.Day;Hour=L.Hour;
 // Horizontal and vertical serpentine routes, from west to east.
 const int Straight[]={1,1,2,1,1,3,0,1,1};
 const int Vertical[]={2,1,2,0,0,0,0,3,0};
 bool Across=(Day+Hour)%2==1;
 FRandomStream Stream((Day%10000)*859+Hour*13);
 for(int I=0;I<9;I++){
  Bent[I]=Across?(I==2||I==3||I==5||I==6):(I==0||I==1||I==2||I==6||I==7||I==8);
  Solution[I]=Across?Straight[I]:Vertical[I];
  int D=Stream.RandRange(I==0?1:0,Bent[I]?3:1);
  Ideal+=FMath::Min(D,4-D);Rot[I]=(Solution[I]+D)&3;
 }
 Trace();
}
void FPumpBoard::Trace()
{
 for(auto& R:Reach)R=0;
 Connected=false;Flow=0;
 int Tile=0,Entry=3;
 while(Tile>=0&&Tile<9&&!Reach[Tile]){
  int Mask=Ports(Tile,Rot[Tile]);
  if(!(Mask&(1<<Entry)))return;
  Reach[Tile]=++Flow;
  int Exit=FMath::CountTrailingZeros(uint32(Mask^(1<<Entry)));
  if(Tile==8&&Exit==1){Connected=Flow==9;return;}
  if((Tile%3==0&&Exit==3)||(Tile%3==2&&Exit==1))return;
  Tile+=Exit==0?-3:Exit==1?1:Exit==2?3:-1;
  Entry=(Exit+2)&3;
 }
}
FString FPumpBoard::Start(const FLife& L,bool Trial)
{
 if(Active)return TEXT("本班已开工。");
 if(!Trial){
  if(L.Story!=18||L.Hour>21)return TEXT("正式检修需复航，最晚 21 点上工。");
  if(L.Energy<9||L.Food<7||L.Mood<10)return TEXT("需要体力 9、饱腹 7、心情 10。");
  if(L.Cash>999999946)return TEXT("钱袋已满。");
 }
 Arrange(L);Demo=Trial;Active=true;return {};
}
void FPumpBoard::Turn(int Dir)
{
 if(!Active||Remain>0||FMath::Abs(Dir)!=1)return;
 Last=Cursor;Spin=Dir;
 Rot[Cursor]=(Rot[Cursor]+Dir+4)&3;Moves++;Remain=.16f;
 Connected=false;
}
void FPumpBoard::Advance(float Dt)
{
 if(Remain<=0)return;
 Remain=FMath::Max(0.f,Remain-Dt);
 if(Remain<=0)Trace();
}
bool FPumpBoard::Finish(FLife& L)
{
 if(!Active||Remain>0||Day!=L.Day||Hour!=L.Hour)return false;
 Trace();if(!Connected)return false;
 FPumpBoard Check;
 if(!Check.Start(L,Demo).IsEmpty())return false;
 if(!Demo){
  L.Cash+=Wage();L.Hour++;L.Energy-=9;L.Food-=7;
  if(Wage()==54)L.Bond[4]=FMath::Min(5,L.Bond[4]+1);
 }
 Active=false;return true;
}
void ATownStage::PumpView(const FPumpBoard& Board)
{
 if(Room!=13)return;
 Skin.Surface->SetVisibility(!Board.Active);People[4].Root->SetVisibility(!Board.Active,true);
 PipeCursor->SetVisibility(Board.Active);
 for(int I=0;I<9;I++){
  int Which=Board.Bent[I]?1:0;
  auto* Tile=PipeTiles[I][Which];
  Tile->SetVisibility(true);PipeTiles[I][1-Which]->SetVisibility(false);
  float A=Board.Rot[I];
  if(I==Board.Last)A-=Board.Spin*FMath::SmoothStep(0.f,.16f,Board.Remain);
  Tile->SetRelativeRotation(FRotator(0,0,A*90));
  if(I==Board.Cursor)PipeCursor->SetRelativeLocation(Tile->GetRelativeLocation());
  PipeLED[I]->SetVisibility(Board.Reach[I]>0&&Board.Remain==0);
  float Pulse=.93f+.16f*FMath::Cos(Time*6-Board.Reach[I]*.76f);
  PipeLED[I]->SetRelativeScale3D(FVector(1.17f,Pulse,Pulse));
 }
 if(Board.Active)Rig->SetActorLocationAndRotation(FVector(-1002,0,141),FRotator::ZeroRotator);
}
bool FPumpBoard::Test()
{
 for(int D=1;D<=14;D++)for(int H=7;H<=21;H++)for(bool Trial:{false,true}){
  FLife L;L.Story=18;L.Hour=H;L.Day=D;
  FPumpBoard B;
  if(!B.Start(L,Trial).IsEmpty()||B.Finish(L)||B.Ideal<=0)return false;
  for(int I=0;I<9;I++){
   B.Cursor=I;
   while(B.Ports(I,B.Rot[I])!=B.Ports(I,B.Solution[I])){
    int Delta=(B.Solution[I]-B.Rot[I]+4)&3;
    int Before=B.Moves;B.Turn(Delta==3?-1:1);B.Turn(-1);
    if(B.Finish(L)||B.Moves!=Before+1)return false;
    B.Advance(.21f);
   }
  }
  if(!B.Connected||B.Moves!=B.Ideal)return false;
  auto Bad=L;Bad.Hour++;if(B.Finish(Bad))return false;
  B.Hint=D%2==0;
  if(!B.Finish(L)||B.Finish(L)||L.Hour!=H+int(!Trial)||L.Cash!=60+(Trial?0:B.Hint?38:54)||L.Bond[4]!=int(!Trial&&!B.Hint))return false;
 }
 return true;
}

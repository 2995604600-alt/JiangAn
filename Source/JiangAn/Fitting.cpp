#include "Fitting.h"

namespace {
int BoltNumber(int First,int At)
{
 // Visit opposite corners to seat the plate evenly.
 static constexpr int Sequence[]={0,3,1,2};
 return First^Sequence[At&3];
}
}
int FFitting::Next() const{return BoltNumber((Day+Hour+int(Urgent))%4,Done);}
bool FFitting::Lit(int I) const
{
 for(int J=0;J<Done;J++)if(BoltNumber((Day+Hour+int(Urgent))%4,J)==I)return true;
 return false;
}
FString FFitting::Start(const FLife& L,bool Trial,bool Express)
{
 if(Active())return TEXT("先交手头这张单。");
 if(!Trial){
  if(L.Story!=18||L.Hour>20)return TEXT("复航后才能正式接活，最晚 20 点开工。");
  if(L.Food<9||L.Energy<13||L.Mood<10)return TEXT("需要饱腹 9、体力 13、心情 10。");
  if(L.Cash>999999886-(Match(L)?10:0))return TEXT("钱袋已满。");
  if(Express&&L.Cash<22)return TEXT("快修要有 22 元备料金，常规单不用。");
 }
 *this=FFitting{};Demo=Trial;Urgent=Express;
 Paired=!Trial&&Match(L);Day=L.Day;Hour=L.Hour;Client=(Day+Hour/2+int(Urgent))%3;
 Step=ESocketStep::Walk;
 return {};
}
void FFitting::Arrive()
{
 if(Step==ESocketStep::Walk)Step=ESocketStep::Select;
}
bool FFitting::Choose(int I)
{
 if(Step!=ESocketStep::Select||I<0||I>3||Lit(I))return false;
 if(I!=Next()){Errors++;Clean=false;return false;}
 Socket=I;Elapsed=0;Force=0;Step=ESocketStep::Attach;return true;
}
void FFitting::Help()
{
 if(Step==ESocketStep::Select)Choose(Next());
 if(Step==ESocketStep::Ready||Step==ESocketStep::Attach){Helper=true;Clean=false;}
}
void FFitting::Advance(float Dt,bool Pulling)
{
 if(Dt<=0)return;
 Elapsed+=Dt;
 if(Step==ESocketStep::Attach){
  if(Elapsed>=.44f){Elapsed=0;Step=ESocketStep::Ready;}
  return;
 }
 if(Step==ESocketStep::Rewind){
  Force=FMath::Max(0.f,Force-182*Dt);
  if(Force<=0){Step=ESocketStep::Ready;Elapsed=0;}
  return;
 }
 if(Step==ESocketStep::Ready&&(Pulling||Helper))Step=ESocketStep::Pull;
 if(Step!=ESocketStep::Pull)return;
 if(Helper||Pulling)Force+=Speed()*Dt;
 if(Helper){
  if(Force<Goal())return;
  Force=Goal();
 }else if(Pulling&&Force<100)return;
 Force=FMath::Min(100.f,Force);
 Elapsed=0;
 if(!Inside()){Step=ESocketStep::Rewind;Clean=false;Errors++;return;}
 Done++;Mark+=int(Clean);Last=Socket;Socket=-1;Clean=true;Helper=false;
 Step=Done==4?ESocketStep::Inspect:ESocketStep::Select;
}
bool FFitting::Collect(FLife& L)
{
 if(Step!=ESocketStep::Inspect||Done!=4||Day!=L.Day||Hour!=L.Hour)return false;
 FFitting Check;if(!Check.Start(L,Demo,Urgent).IsEmpty()||Check.Paired!=Paired)return false;
 if(!Demo){
  L.Hour+=2;L.Food-=9;L.Energy-=13;L.Cash+=Wage();
  L.Mood=FMath::Min(100,L.Mood+Mark);
  if(Mark==4)L.Bond[4]=FMath::Min(5,L.Bond[4]+1);
 }
 Step=ESocketStep::Idle;return true;
}
bool FFitting::Test()
{
 int Cases=0;
 for(int FPS:{10,30,60,144})for(int D=1;D<=8;D++)for(int H:{8,13,20})for(bool Fast:{false,true})for(bool Trial:{false,true})for(int Pattern:{0,1,2,3}){
  FLife L;L.Day=D;L.Hour=H;L.Story=18;
  if(D%2==0){
   L.Freight.Trips=1;L.Freight.Type=(D==4?2:0);L.Freight.Day=D;L.Freight.Hour=D==6?H-1:H;
  }
  FFitting Job;
  if(!Job.Start(L,Trial,Fast).IsEmpty()||Job.Start(L,Trial,Fast).IsEmpty()||Job.Choose(0)||Job.Collect(L))return false;
  Job.Arrive();int Seen=0;
  for(int K=0;K<4;K++){
   int I=Job.Next();
   if((Seen&(1<<I))||Job.Lit(I)||(K%2&&((Job.Last^I)!=3)))return false;
   Seen|=1<<I;
   if(!K&&Pattern==1&&Job.Choose(I^1))return false;
   if(Pattern==2)Job.Help();else if(!Job.Choose(I))return false;
   if(Job.Choose(I))return false;
   float Dt=1.f/FPS;
   for(int Tick=0;Tick<FPS&&Job.Step==ESocketStep::Attach;Tick++)Job.Advance(Dt,false);
   if(Job.Step!=ESocketStep::Ready)return false;
   if(!K&&Pattern==3){
    Job.Advance(Dt,true);Job.Advance(Dt,false);
    if(Job.Step!=ESocketStep::Rewind)return false;
    for(int Tick=0;Tick<FPS;Tick++)Job.Advance(Dt,false);
    for(int Tick=0;Tick<FPS*3&&Job.Step!=ESocketStep::Rewind;Tick++)Job.Advance(Dt,true);
    if(Job.Errors!=2)return false;
    for(int Tick=0;Tick<FPS;Tick++)Job.Advance(Dt,false);
   }
   int Frames=FMath::RoundToInt(Job.Goal()*FPS/Job.Speed());
   for(int Tick=0;Tick<Frames;Tick++)Job.Advance(Dt,true);
   for(int Tick=0;Tick<3;Tick++)Job.Advance(Dt,false);
   if(Job.Done!=K+1||!Job.Lit(I)||L.Hour!=H||L.Cash!=60||(K<3&&Job.Collect(L)))return false;
  }
  bool MatchExpected=!Trial&&(D==2||D==8);
  if(Job.Paired!=MatchExpected)return false;
  if(MatchExpected){
   FLife Missing=L;Missing.Freight.Type=1;
   if(Job.Collect(Missing)||Missing.Cash!=60)return false;
  }
  FLife Changed=L;Changed.Hour++;
  if(Job.Collect(Changed)||!Job.Collect(L)||Job.Collect(L))return false;
  int Good=Pattern==2?0:Pattern==0?4:3;
  int Expected=(Fast?82:68)+(Fast?8:5)*Good-(Fast&&(Pattern==1||Pattern==3)?22:0);
  if(MatchExpected)Expected+=10;
  if(!Trial&&FFitting::Match(L))return false;
  if(Job.Mark!=Good||L.Hour!=H+(Trial?0:2)||L.Cash!=60+(Trial?0:Expected)||L.Bond[4]!=int(!Trial&&Pattern==0)||L.Energy!=(Trial?90:77)||L.Food!=(Trial?75:66))return false;
  Cases++;
 }
 FLife L;L.Story=18;L.Hour=21;FFitting Job;
 if(Job.Start(L,false,false).IsEmpty())return false;
 L.Hour=20;L.Cash=21;
 if(Job.Start(L,false,true).IsEmpty())return false;
 UE_LOG(LogTemp,Display,TEXT("CANAL shipyard transactions %d"),Cases);
 return Cases==1536;
}

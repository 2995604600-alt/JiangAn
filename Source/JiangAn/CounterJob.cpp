#include "CounterJob.h"

// No charge or story change until the bicycle is handed back. Jobs stay in the HUD only.
FString FCounterJob::Begin(const FLife& Life)
{
 if(Active())return TEXT("先交还手里的车。");
 FLife Check=Life;
 FString Why=Check.Apply(4,0);
 if(!Why.IsEmpty())return Why;
 *this=FCounterJob{};
 Step=ECounterStep::Interview;
 Client=Life.Rider();Issue=Life.Fault();
 return {};
}
FString FCounterJob::Pay(FLife& Life) const
{
 if(Life.Rider()!=Client||Life.Fault()!=Issue||Rate<0||Rate>2||Answer<0||Answer>2)return TEXT("工单已变化，请重新接单。");
 if(Life.Stall)return Life.Repair(Rate,Answer);
 if(Rate!=0)return TEXT("开摊后可以自己报价。");
 FString Why=Life.Apply(4,0);
 if(Why.IsEmpty()&&Answer==Issue&&Misses==0)Life.Cash+=7;
 return Why;
}
FString FCounterJob::Quote(const FLife& Life,int Choice)
{
 if(Step!=ECounterStep::Estimate)return TEXT("请先确认故障。");
 FCounterJob Draft=*this;Draft.Rate=Choice;
 FLife Preview=Life;
 FString Why=Draft.Pay(Preview);
 if(!Why.IsEmpty())return Why;
 Rate=Choice;Step=ECounterStep::Collect;
 return {};
}
FString FCounterJob::Finish(FLife& Life)
{
 if(Step!=ECounterStep::Return)return TEXT("还没到交车的时候。");
 FLife Next=Life;
 FString Why=Pay(Next);
 if(!Why.IsEmpty())return Why;
 Life=MoveTemp(Next);
 Step=ECounterStep::Idle;
 return {};
}
bool FCounterJob::Tick(float Dt,bool Close,bool Tap,bool Held,int Choice)
{
 if(Step!=ECounterStep::Tune)return false;
 if(!Close){
  if(Pressed)++Misses;
  Pressed=false;Elapsed=Needle=0;
  return false;
 }
 bool Good=false;
 if(Issue==0){
  if(!Pressed&&Tap)Pressed=true;
  if(!Pressed)return false;
  Needle+=Dt*.44f;
  if(Held&&Needle<=1.f)return false;
  Good=Needle>=.58f&&Needle<=.83f;
  Pressed=false;Needle=0;
 }else if(Issue==1){
  Elapsed+=Dt;
  Needle=1.f-FMath::Abs(1.f-FMath::Fmod(Elapsed*.76f,2.f));
  if(!Tap)return false;
  Good=FMath::Abs(Needle-Center())<=.115f;
 }else{
  if(Choice<0||Choice>2)return false;
  Good=Choice==Link();
 }
 if(!Good){++Misses;return false;}
 if(++Round==(Issue==0?1:Issue==1?2:4))Step=ECounterStep::Return;
 return true;
}
bool FCounterJob::Test()
{
 int Runs=0;
 for(int Day=1;Day<=6;++Day)for(int Hour=7;Hour<=19;++Hour)for(int Price=0;Price<3;++Price)
 for(int Stock:{0,1,6})for(int RateChoice=0;RateChoice<3;++RateChoice)for(int Offset:{0,1}){
  FLife Original;Original.Stall=1;Original.Skill=5;Original.Day=Day;Original.Hour=Hour;
  Original.Tools=Day%4;Original.Stock=Stock;Original.Price=Price;Original.Bond[Original.Rider()]=Day%6;
  auto L=Original,Check=Original;
  FCounterJob J;
  int Diagnosis=(L.Fault()+Offset)%3;
  bool Allowed=Check.Repair(RateChoice,Diagnosis).IsEmpty();
  FString Why=J.Begin(L);
  if(Why.IsEmpty()){
   J.Answer=Diagnosis;J.Step=ECounterStep::Estimate;
   Why=J.Quote(L,RateChoice);
  }
  if(Allowed!=Why.IsEmpty()||L.Cash!=60||L.Hour!=Hour||L.Stock!=Stock||L.Receipts.Num())return false;
  if(!Allowed)continue;
  if(J.Finish(L).IsEmpty())return false;
  J.Step=ECounterStep::Return;
  if(!J.Finish(L).IsEmpty()||J.Finish(L).IsEmpty())return false;
  if(L.Hour!=Check.Hour||L.Energy!=Check.Energy||L.Cash!=Check.Cash||L.Mood!=Check.Mood||L.Stock!=Check.Stock||
     L.Sales!=Check.Sales||L.Profit!=Check.Profit||L.Receipts.Num()!=1||L.Bond[J.Client]!=Check.Bond[J.Client]||
     L.Receipts[0].Amount!=L.Cash-60||L.Receipts[0].Kind!=Check.Receipts[0].Kind||!L.Review(J.Client))return false;
  ++Runs;
 }
 for(int IssueId=0;IssueId<3;IssueId++){
  FCounterJob J;J.Step=ECounterStep::Tune;J.Client=3;J.Issue=IssueId;
  if(J.Tick(.01f,true,true,false,1)||J.Misses!=1)return false;
  if(IssueId==0){
   J.Tick(.1f,true,true,true,-1);
   J.Tick(.1f,false,false,false,-1);
   if(J.Misses!=2||J.Pressed||J.Needle!=0)return false;
   for(int I=0;I<90;I++)J.Tick(1.f/60,true,I==0,true,-1);
   J.Tick(.01f,true,false,false,-1);
  }else if(IssueId==1){
   for(int I=0;I<100;I++)J.Tick(.016f,true,FMath::Abs(J.Needle-J.Center())<.04f,false,-1);
  }else for(int I=0;I<4;I++)J.Tick(.01f,true,false,false,J.Link());
  if(J.Step!=ECounterStep::Return)return false;
 }
 FLife A;A.Energy=17;FCounterJob Apprentice;
 if(Apprentice.Begin(A).IsEmpty())return false;
 A.Energy=90;A.Story=10;
 if(!Apprentice.Begin(A).IsEmpty())return false;
 Apprentice.Answer=Apprentice.Issue;Apprentice.Step=ECounterStep::Estimate;
 if(Apprentice.Quote(A,1).IsEmpty()||!Apprentice.Quote(A,0).IsEmpty())return false;
 Apprentice.Step=ECounterStep::Return;
 if(!Apprentice.Finish(A).IsEmpty()||A.Skill!=1||A.Story!=11||A.Cash!=92||A.Stock!=6||A.Hour!=10)return false;
 UE_LOG(LogTemp,Display,TEXT("CANAL priced batches=%d"),Runs);
 return Runs>2000;
}


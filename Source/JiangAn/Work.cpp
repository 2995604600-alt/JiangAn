#include "River.h"

void ARiverHUD::Commit()
{
 if(!Testing)SaveFailed=!Life.Save(Slot);
}
void ARiverHUD::Open(int P,bool Chat)
{
 if(Panel)return;
 Person=P;
 Feedback.Empty();
 if(Chat){Panel=1;return;}
 if(P==4&&Life.Stall){
  FLife Preview=Life;
  Note=Preview.Apply(4,0);
  if(Note.IsEmpty())Panel=6;
  return;
 }
 if(P!=3&&P!=5){Do(P,0);return;}
 FLife Check=Life;
 Note=Check.Apply(P,0);
 if(!Note.IsEmpty())return;
 Panel=P==5?2:3;
 Round=Hits=0;
 Clock=.75f;
 Address=FMath::RandRange(1,300);
}
void ARiverHUD::Select(int Choice)
{
 if(!Panel)return;
 if(Choice<0){
  if(Panel==2||Panel==3)Note=TEXT("已取消工作，时间和收入不变");
  Panel=0;return;
 }
 if(Panel==9){
  if(Choice==0){Panel=4;Feedback.Empty();}
  return;
 }
 if(Panel==8)return;
 if(Panel==6||Panel==7){
  if(Panel==6&&Choice==1){
   FLife Check=Life;
   Feedback=Check.Repair(1,0);
   if(Feedback.IsEmpty())Panel=7;
   return;
  }
  int Before=Life.Cash;
  bool Diagnostic=Panel==7,Correct=Choice==Life.Fault();
  Feedback=Life.Repair(Diagnostic?1:Choice,Choice);
  if(Feedback.IsEmpty()){
   const TCHAR* Result=Diagnostic?(Correct?TEXT("诊断正确  交情 +1"):TEXT("返工完成  心情 -3")):Choice==2?TEXT("街坊价  交情 +2"):TEXT("常规交车");
   Note=FString::Printf(TEXT("%s    本班收入 %d 元"),Result,Life.Cash-Before);
   Cue(EStreetCue::Paid);Panel=0;Commit();
  }
  return;
 }
 if(Panel==4 || Panel==5){
  bool Journal=Panel==4;
  if(Journal && Choice!=0)return;
  Feedback=Journal?Life.Quest(Person):Life.Manage(Choice);
  if(Feedback.IsEmpty()){
   Note=Journal?(Life.Story%3?TEXT("委托已接下，按 J 查看目标"):TEXT("交差成功，收到报酬与交情")):TEXT("账本已更新");
   Commit();
   if(Journal)Panel=0;
  }
  return;
 }
 if(Panel==1){
  if(Choice==2){
   const auto Job=Life.Errand(Person);
   Feedback=Life.RunErrand(Person);
   if(Feedback.IsEmpty()){
    Note=FString::Printf(TEXT("%s   +%d 元    交情 +1"),Job.Label,Job.Income);
    Panel=0;Commit();
   }
   return;
  }
  if(Choice>1)return;
  if(!Life.Talk(Person,Choice==1)){
   Feedback=Life.Visit[Person]==Life.Day?TEXT("今天聊过了，明天再来吧。"):TEXT("需要 5 体力和 1 小时。");
   return;
  }
  Note=Choice?TEXT("搭了把手   交情 +2（上限 5）"):TEXT("聊了一会儿   心情 +4（上限 100）");
  Panel=0;Commit();return;
 }
 bool Sort=Panel==2;
 if(!Sort&&Choice!=0)return;
 int Correct=(Address-1)/100;
 bool Success=Sort?Choice==Correct:FMath::Abs(FMath::Sin(Clock*2*PI))<=.32f;
 if(Success)Hits++;
 Feedback=Success?TEXT("稳稳接住了！"):TEXT("偏了，下次看准绿区。");
 if(Sort)Feedback=Success?TEXT("分拣正确！"):FString::Printf(TEXT("上一件应放到 %d 号筐。"),Correct+1);
 Address=FMath::RandRange(1,300);
 Round++;
 if(Round<(Sort?5:3)){
  Cue(Success?EStreetCue::Match:EStreetCue::Miss);
  if(!Sort)Clock=Round%2?.25f:.75f;
  return;
 }
 int Bonus=Hits*(Sort?4:8);
 int Wage=Life.Offer(Person,0).Income;
 Note=Life.Apply(Person,0);
 if(Note.IsEmpty()){
  Life.Cash+=Bonus;Cue(EStreetCue::Paid);
  Note=FString::Printf(TEXT("%s  %d/%d   底薪 %d + 奖金 %d 元"),Sort?TEXT("分拣"):TEXT("搬货"),Hits,Round,Wage,Bonus);
  Commit();
 }
 Panel=0;
}


#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace {
const TCHAR* FreightKind(int I){return I==0?TEXT("零件"):I==1?TEXT("新茶"):TEXT("鲜果");}
}
FString FQuayFavor::Start(const FLife& L,int Who,bool Trial)
{
 if(Owner>=0||Closed||Who<4||Who>5)return TEXT("下趟船再说。");
 int T=Who==4?0:(L.Day+L.Hour/2)%3;
 FFreight Check;
 FString Why=Check.Begin(L,T,Trial);
 if(!Why.IsEmpty())return Why;
 Owner=Who;Kind=T;Demo=Trial;return {};
}
bool FQuayFavor::Deliver(const FFreight& J)
{
 if(Owner<0||Ready||Closed||J.Active()||J.Count!=2||J.Type!=Kind||J.Demo!=Demo||J.Stars<Goal())return false;
 Ready=true;return true;
}
bool FQuayFavor::Pay(FLife& L,int Who)
{
 if(!Ready||Owner!=Who||Closed||L.Cash>1000000000-Tip())return false;
 if(!Demo){L.Cash+=Tip();L.Bond[Who]=FMath::Min(5,L.Bond[Who]+1);}
 Closed=true;return true;
}
FString FQuayFavor::Hint() const
{
 if(Owner<0||Closed)return {};
 const TCHAR* Name=Owner==4?TEXT("老周"):TEXT("小满");
 if(Ready)return FString::Printf(TEXT("已装船   /   回东岸街按 %s 找%s，R 交谈后按 2 交差"),Owner==4?TEXT("Y"):TEXT("T"),Name);
 return FString::Printf(TEXT("%s托付   /   %s两箱，至少精准 %d 箱   /   %s"),Name,FreightKind(Kind),Goal(),Demo?TEXT("练习"):TEXT("返航前交差"));
}
void ARiverHUD::NeighborHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 int Who=Town->Speaker;
 bool Zhou=Who==4;
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Hover=[&](int X,int Y,int W,int H){return MX>=X&&MY>=Y&&MX<X+W&&MY<Y+H;};
 const FLinearColor Ink(.012f,.027f,.047f,.96f),Slate(.048f,.108f,.146f),Gold(1,.71f,.32f),Mint(.46f,.93f,.82f),White(.99f,.94f,.84f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor Color){DrawRect(Color,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Line,float Size,FLinearColor Color){DrawText(Line,Color,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 if(Key(EKeys::Q)||(Click&&Hover(1024,584,184,53))){
  Town->EndInterview();QuayShown.Empty();Town->Step(0,{},false,Life.Hour,Life.Day%3==0,false);
  Note=Favor.Owner>=0&&!Favor.Closed?Favor.Hint():TEXT("聊完了。按 1 去茶坊，按 2 去货栈。");return;
 }
 bool Mine=Favor.Owner==Who;
 bool Other=Favor.Owner>=0&&!Mine;
 int T=Mine?Favor.Kind:Zhou?0:(Life.Day+Life.Hour/2)%3;
 if(Key(EKeys::One)||(Click&&Hover(724,386,484,51))){
  Topic=1;Town->Speak(true);
 }else if(Key(EKeys::Two)||(Click&&Hover(724,447,484,51))){
  Topic=2;QuayReply.Reset();
  if(Favor.Closed)QuayReply=TEXT("这一趟够忙了，歇歇吧。");
  else if(Other)QuayReply=TEXT("先忙完手上的托付吧。");
  else if(!Mine){QuayReply=Favor.Start(Life,Who,TeaPreview);Mine=Favor.Owner==Who;}
  else if(Favor.Ready){
   if(Favor.Pay(Life,Who)){
    Topic=4;
    if(!TeaPreview){Commit();Town->ShowMood(2);}
   }else QuayReply=TEXT("钱袋太满，暂时收不了谢礼。");
  }
  Town->Speak(Topic==4);
 }else if(Key(EKeys::Three)||(Click&&Hover(724,508,484,51))){
  Topic=3;Town->Speak(false);
 }
 int Pan=int(Down(EKeys::C))-int(Down(EKeys::Z));
 Town->Step(Dt,{},false,Life.Hour,Life.Day%3==0,false);
 Town->InterviewPose(Dt,Pan);
 Box(683,61,565,598,Ink);Box(683,61,6,598,Gold);
 Text(722,88,Zhou?TEXT("老周"):TEXT("小满"),2.05f,Gold);
 Text(895,101,FString::Printf(TEXT("%s   /   交情 %d 级"),Zhou?TEXT("修车师傅"):TEXT("跑腿骑手"),Life.Bond[Who]),1.22f,Mint);
 Box(724,155,484,2,Slate);
 FString A,B,C;
 if(Topic==1){
  A=Zhou?TEXT("从前这河上最后一班船，是给我留的。"):TEXT("我头回过江送单，把地址看反了。");
  B=Zhou?TEXT("那会儿我在船厂当学徒，收工晚。"):TEXT("绕着这条街，整整骑了三圈。");
  C=Zhou?TEXT("现在啊，我想帮他们多开几年船。"):TEXT("老周给我画了张图，我还留着呢。");
 }else if(Topic==2){
  A=QuayReply.IsEmpty()?TEXT("说定了，去顺风货栈吧。"):QuayReply;
  if(QuayReply.IsEmpty()){
   B=FString::Printf(TEXT("选 %s，装两箱，至少精准 %d 箱。"),FreightKind(T),Favor.Goal());
   C=TEXT("返航前来找我，按 2 交差。");
  }
 }else if(Topic==3){
  A=TEXT("别急着下钩，先松手，再按住 Shift。");
  B=TEXT("等稳了，取箱和放箱都要一次对准。");
  C=TEXT("用 T 也能装船，但这箱不算精准。");
 }else if(Topic==4){
  A=Zhou?TEXT("好手艺！船厂有这批轴承就放心了。"):TEXT("这回赶得上了！我去给南桥捎个信。");
  B=TeaPreview?TEXT("练习完成，不计收入和交情。"):FString::Printf(TEXT("收到谢礼 %d 元，交情最高 5 级。"),Favor.Tip());
  C=SaveFailed?TEXT("保存失败，请检查磁盘。"):TEXT("顺风，一路平安。");
 }else if(Favor.Closed||Other){
  A=Favor.Closed?TEXT("这一趟辛苦了。"):TEXT("听说有人托你捎货？先忙正事吧。");
  B=Zhou?TEXT("有空来店里坐，给车上点油。"):TEXT("路上慢点，栈桥滑。");
 }else if(Mine&&Favor.Ready){
  A=TEXT("看到船上的箱子了，干得漂亮。");B=TEXT("按 2 交差，别忘了再上船。");
 }else{
  A=Mine?TEXT("记得我们约好那批货吗？"):Zhou?TEXT("船厂要修绞盘，缺两箱轴承。"):TEXT("南桥那边催得紧，帮我捎点货吧？");
  B=FString::Printf(TEXT("%s两箱，至少精准 %d 箱。"),FreightKind(T),Zhou?2:1);
  C=TeaPreview?TEXT("咱先练一趟，熟悉熟悉。"):FString::Printf(TEXT("货栈照常结算，我再给你 %d 元。"),Zhou?22:12);
 }
 FString All=A+TEXT("|")+B+TEXT("|")+C;
 if(All!=QuayShown){QuayShown=All;Town->Say(A,B,C);}
 Text(724,184,A.Left(Town->Spoken(0)),1.29f,White);Text(724,227,B.Left(Town->Spoken(1)),1.29f,White);Text(724,270,C.Left(Town->Spoken(2)),1.29f,White);
 Text(724,333,TeaPreview?TEXT("练习   /   仅这一趟有效，返航或退出即结束"):TEXT("一趟只接一单   /   返航或退出前记得交差"),1.12f,Mint);
 auto Button=[&](int X,int Y,int W,const TCHAR* Caption){
  bool Hot=Hover(X,Y,W,51);
  Box(X,Y,W,51,Hot?Gold:Slate);Text(X+17,Y+10,Caption,1.23f,Hot?Ink:White);
 };
 Button(724,386,484,Zhou?TEXT("[1]   以前也在码头上班？"):TEXT("[1]   还记得第一单吗？"));
 Button(724,447,484,Favor.Closed||Other?TEXT("[2]   再聊两句"):Mine?Favor.Ready?TEXT("[2]   交差"):TEXT("[2]   确认货单"):TEXT("[2]   接下托付"));
 Button(724,508,484,TEXT("[3]   怎么才能精准装船？"));
 Text(724,596,TEXT("Z / C   转动视角"),1.14f,Mint);
 Button(1024,584,184,TEXT("[Q]  告辞"));
}

#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

const TCHAR* ARiverHUD::TeaReview(int Who) const
{
 if(Who!=2||Life.Day!=TeaReviewDay)return nullptr;
 return TeaRating==2?TEXT("两罐都香！明早煮茶叶蛋，给你留一颗。"):
  TeaRating==1?TEXT("那罐好茶我留着了，等你来喝。"):TEXT("炒茶别心急，火候到了再起锅。");
}

void ARiverHUD::TeaHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 auto& J=Tea;
 const FLinearColor Ink(.012f,.035f,.031f,.96f),Blue(.047f,.132f,.116f,.98f),Gold(1,.65f,.24f),Mint(.37f,.91f,.72f),White(1,.94f,.83f);
 const TCHAR* Names[]={TEXT("春芽"),TEXT("岩茶"),TEXT("红茶")};
 const TCHAR* Mode[]={TEXT("练习"),TEXT("跟班"),TEXT("自营")};
 auto Box=[&](float X,float Y,float W,float H,FLinearColor Color){DrawRect(Color,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Msg,float Size,FLinearColor Color){DrawText(Msg,Color,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 auto Over=[&](float X,float Y,float W,float H){return MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 auto Hit=[&](float X,float Y,float W,float H){return Click&&Over(X,Y,W,H);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Button=[&](int K,const FString& Caption){
  int X=617+K*210;bool Hot=Over(X,632,202,51);
  Box(X,632,202,51,Hot?Gold:Blue);Text(X+12,644,Caption,1.22f,Hot?Ink:White);
 };
 int Choice=-1;
 for(int K=0;K<3;K++)if(Key(K==0?EKeys::One:K==1?EKeys::Two:EKeys::Three)||Hit(617+K*210,632,202,51))Choice=K;
 bool F=Key(EKeys::F)||Key(EKeys::SpaceBar)||Hit(1023,85,237,49);
 bool T=Key(EKeys::T)||Hit(19,85,250,49);
 auto Near=[&](int I){return (Town->Here-Town->TeaStop(I)).Size()<40.;};
 auto Go=[&](int I){
  Town->Path.Reset();Town->Path.Add({Town->Here.X,-91});Town->Path.Add({Town->TeaStop(I).X,-91});Town->Path.Add(Town->TeaStop(I));
 };
 if(Key(EKeys::Q)||Hit(1038,17,222,56)){
  if(!J.Active()){
   Town->CrossBank(false);Town->Step(0,{},false,Life.Hour,false,false);
   Note=TeaPreview?TEXT("试做结束，回到候船区。"):TEXT("已用返程票回到南桥渡口。");
   Favor=FQuayFavor{};TeaPreview=false;J=FTeaShift{};return;
  }
  J=FTeaShift{};Town->Path.Reset();Note=TEXT("本炉取消，不扣鲜叶钱和状态。");
 }else if(!J.Active()){
  if(Key(EKeys::H)||Hit(542,17,479,56)){
   Tea=FTeaShift{};Town->EastRoom(11);ShowBill=false;AdviceTime=0;
   Note=TEXT("按 T 找小满、Y 找老周，走近按 R 交谈，或按 4 去泵房。");
   Town->Step(0,{},false,Life.Hour,false,false);return;
  }
  if(Choice>=0){
   Note=TeaPreview&&Choice>0?FString(TEXT("试做只开放练习。复航后按 G 乘船上工。")):J.Begin(Life,Choice);
   if(Note.IsEmpty()){Town->Path.Reset();Note=TEXT("按 1、2、3 走到对应的茶盘。");}
  }
 }else if(J.Stage==ETeaStep::Select){
  if(Choice>=0)Go(Choice);
  if(F){
   int At=-1;
   for(int I=0;I<3;I++)if(Near(I))At=I;
   if(At<0)Note=TEXT("请先走到茶盘前。");
   else if(!J.Select(At)){Note=TEXT("茶叶品种不对。重新选盘。");Cue(EStreetCue::Miss);}
   else{
    Town->Path.Reset();Town->FaceWork(0);
    Note=TEXT("已取鲜叶。按 T 去铁锅，按 F 开火。");Cue(EStreetCue::Match);
   }
  }
 }else if(J.Stage==ETeaStep::Roast){
  if(F){
   if(J.Lift()){
    Note=TEXT("出锅！按 T 去右侧封罐台。");Cue(EStreetCue::Match);
   }else{Note=TEXT("火候不足，等指针进入绿区再按 F。");Cue(EStreetCue::Miss);}
  }
  int Before=J.Errors;
  J.Tick(Dt);
  if(Before!=J.Errors){Note=TEXT("过火了，鲜叶已换新，再试一次。");Cue(EStreetCue::Miss);}
 }else{
  int Id=J.Stage==ETeaStep::Carry?3:4;
  if(T)Go(Id);
  if(F){
   if(!Near(Id))Note=TEXT("按 T 到工位前，再按 F。");
   else{
    Town->Path.Reset();Town->Here=Town->TeaStop(Id);Town->FaceWork(0);
    if(Id==3){J.Fire();Note=TEXT("火候到了绿区，按 F 出锅。");}
    else if(!J.Pack(Life)){J=FTeaShift{};Note=TEXT("上工条件有变，已取消本炉。");}
    else{
     Town->ShowMood(1.8f);
     if(J.Active())Note=TEXT("第一罐好了。再按单取一盘鲜叶。");
     else if(J.Mode){
      TeaReviewDay=Life.Day;TeaRating=J.Exact;
      Note=FString::Printf(TEXT("优品 %d 罐，净赚 %d 元。%s"),J.Exact,J.Net(),J.Exact==2?TEXT("兰姨夸你手艺好。"):TEXT("兰姨收下了茶。"));Commit();Cue(EStreetCue::Paid);
     }else Note=FString::Printf(TEXT("练习完成，优品 %d 罐，不计工时。"),J.Exact);
    }
   }
  }
 }
 bool Hot=J.Stage==ETeaStep::Roast;
 Town->Carry=J.Stage==ETeaStep::Carry||J.Stage==ETeaStep::Pack;
 Town->FruitWeight(Town->Carry?.45f:0);
 Town->SetRoast(Hot);
 FVector2D Axis(int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)));
 if(Town->Path.IsEmpty()&&J.Active()&&Town->Here.Y>-65)Town->FaceWork(0);
 Town->Step(Dt,Hot?FVector2D::ZeroVector:Axis,Down(EKeys::LeftShift),Life.Hour,false,false);
 Town->AtTea(J,Dt);
 Box(19,17,505,56,Ink);Box(19,17,5,56,Gold);
 Text(35,29,FString::Printf(TEXT("东岸茶坊   /   第 %d 天   %02d:00   ¥ %d"),Life.Day,Life.Hour,Life.Cash),1.35f,Gold);
 Box(1038,17,222,56,Ink);Text(1053,30,J.Active()?TEXT("[Q]  取消本炉"):TeaPreview?TEXT("[Q]  结束试做"):TEXT("[Q]  免费返航"),1.21f,Mint);
 Box(19,547,1242,157,Ink);Box(19,547,5,157,Gold);
 Text(37,650,SaveFailed?TEXT("保存失败，请检查磁盘。"):Note,1.12f,White);
 if(!J.Active()){
  Box(542,17,479,56,Blue);Text(559,29,TEXT("[H]  逛东岸街   /   顺风货栈"),1.26f,Mint);
  Text(37,562,TeaPreview?TEXT("渡口试做   /   免费练习两罐，完成六章后可乘船到店上工。"):TEXT("兰姨的订单   /   两罐茶，两小时，体力 -16，饱腹 -10，最晚 20 点开工。"),1.29f,Gold);
  Text(37,603,FString::Printf(TEXT("跟班底薪 68 元，优品每罐加 5 元。自营收入 91 元，优品每罐加 20 元，扣鲜叶钱 %d 元。"),Life.Day%3==0?38:28),1.16f,Mint);
  Button(0,TEXT("[1]  免费练习"));
  if(!TeaPreview){Button(1,TEXT("[2]  跟班"));Button(2,TEXT("[3]  自营"));}
  return;
 }
 Box(542,17,479,56,Ink);
 Text(558,29,FString::Printf(TEXT("%s  /  第 %d 罐   优品 %d   失误 %d"),Mode[J.Mode],J.Round+1,J.Exact,J.Errors),1.24f,Gold);
 Box(1023,85,237,49,Ink);
 const TCHAR* Action=Hot?TEXT("出锅"):J.Stage==ETeaStep::Select?TEXT("取茶"):J.Stage==ETeaStep::Carry?TEXT("开火"):TEXT("封罐");
 Text(1040,95,FString::Printf(TEXT("[F]   %s"),Action),1.27f,Mint);
 Text(37,562,FString::Printf(TEXT("兰姨要一罐%s    /    目标火候 %d–%d    /    %s"),Names[J.Variety()],J.Low(),J.Low()+18,J.Clean?TEXT("全对即优品"):TEXT("本罐按普通品结算")),1.32f,Gold);
 if(Hot){
  Box(36,609,875,19,Blue);Box(36+8.75f*J.Low(),609,157.5f,19,Mint);
  Box(33+8.75f*J.Heat,601,6,35,White);
  Text(945,599,FString::Printf(TEXT("火候  %d    [F]  出锅"),int(J.Heat)),1.31f,J.Heat>=J.Low()?Mint:Gold);
 }else if(J.Stage==ETeaStep::Select){
  Text(37,603,TEXT("按对应数字去取茶。取错茶、过早或过晚出锅都可重试。"),1.19f,Mint);
  for(int I=0;I<3;I++)Button(I,FString::Printf(TEXT("[%d]  %s"),I+1,Names[I]));
 }else{
  Box(19,85,250,49,Ink);Text(34,95,J.Stage==ETeaStep::Carry?TEXT("[T]  去铁锅"):TEXT("[T]  去封罐台"),1.21f,Mint);
  Text(37,603,J.Stage==ETeaStep::Carry?TEXT("按 T 去铁锅，F 开火。火候进入绿区时再按一次 F。"):TEXT("按 T 走到封罐台，按 F 交货。"),1.18f,Mint);
 }
}

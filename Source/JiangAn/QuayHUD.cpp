#include "RiverMode.h"
#include "QuayStops.h"
#include "Core/DataTable.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

using namespace Quay;
namespace
{
using A=EQuayAction;
using Pnl=EQuayPanel;
FLinearColor Hue(uint32 RGB,float Alpha=1)
{
    auto C=FLinearColor::FromSRGBColor(FColor(RGB>>16,(RGB>>8)&255,RGB&255));
    C.A=Alpha;
    return C;
}
const auto Ink=Hue(0x020608,.94f), Tile=Hue(0x081114,.97f), Gold=Hue(0xff9628);
const auto Paper=Hue(0xfff4d4), Mint=Hue(0x4addad), Dim=Hue(0xadc1bc), Rule=Hue(0x568fcc,.33f);
const auto Raised=Hue(0x193438), Hover=Hue(0x275456), Red=Hue(0xcc4444);
}

void AQuayHUD::Click(float X,float Y)
{
    auto* P=Cast<AQuayWalker>(GetOwningPawn());
    if (!P || P->Panel!=Drawn) return;
    const FVector2D At(X,Y);
    for (int32 I=Buttons.Num()-1;I>=0;--I)
    {
        const auto& Hit=Buttons[I];
        if (Hit.Bounds.IsInsideOrOn(At)) { P->Act(Hit.Action,Hit.Index); return; }
    }
    if (Drawn==Pnl::Street && StreetBounds.IsInsideOrOn(At)) P->PointAt(X,Y);
}

void AQuayHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* P=Cast<AQuayWalker>(GetOwningPawn());
    if (!Canvas || !P || !P->Life) return;
    Buttons.Reset();
    Drawn=P->Panel;
    const auto& S=P->Life->Snapshot();
    const float K=FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f);
    if (K<=0) return;
    const float W=Canvas->SizeX/K,H=Canvas->SizeY/K, Bottom=H-128;
    const int32 Focus=P->Nearby();
    const bool Main=Drawn==Pnl::Street, Late=S.Meta.Hour>=23;
    const bool Interior=IsBuilding(P->Room);
    const TCHAR* Location=P->Room==Books?TEXT("索道书局  /  二楼阅览区"):P->Room==Gym?TEXT("半坡健身房"):TEXT("滨江步道");
    float MouseX=-1,MouseY=-1;
    if (auto* PC=GetOwningPlayerController()) PC->GetMousePosition(MouseX,MouseY);
    const FVector2D Mouse(MouseX,MouseY);
    auto Rect=[&](float X,float Y,float Width,float Height,FLinearColor C)
    {
        DrawRect(C,X*K,Y*K,Width*K,Height*K);
    };
    auto Card=[&](float X,float Y,float Width,float Height,FLinearColor C)
    {
        Rect(X+4,Y,Width-8,Height,C);
        Rect(X,Y+4,4,Height-8,C); Rect(X+Width-4,Y+4,4,Height-8,C);
    };
    auto Label=[&](FString Text,float X,float Y,float Size,FLinearColor C,float Max=0,float Align=0)
    {
        auto* Font=GEngine->GetMediumFont();
        float TW=0,TH=0;
        GetTextSize(Text,TW,TH,Font,1.f);
        const float Scale=K*(Max>0 && TW>0?FMath::Min(Size/16.f,Max/TW):Size/16.f);
        DrawText(Text,C,X*K-Align*TW*Scale,Y*K-TH*Scale*.5f,Font,Scale);
    };
    auto Button=[&](float X,float Y,float Width,float Height,FString Text,A Action,int32 Index=0,
                    bool Primary=false,bool Enabled=true)
    {
        const FBox2D Bounds(FVector2D(X*K,Y*K),FVector2D((X+Width)*K,(Y+Height)*K));
        const bool Hot=Enabled && Bounds.IsInsideOrOn(Mouse);
        const auto Fill=Enabled?(Primary?(Hot?Paper:Gold):(Hot?Hover:Raised)):Hue(0x182325,.7f);
        Card(X,Y,Width,Height,Fill);
        Label(Text,X+.5f*Width,Y+.5f*Height,18,Enabled?(Primary?Tile:Paper):Hue(0x81908b),Width-14,.5f);
        Buttons.Add({Bounds,Enabled?Action:A::None,Index});
    };

    // Keep the scene between the persistent clock and the action bar.
    StreetBounds=FBox2D(FVector2D(0,72*K),FVector2D(W*K,Bottom*K));
    Rect(0,0,W,72,Ink);
    for (int Row=0;Row<3;++Row)
        for (int J=0;J<4;++J)
            DrawLine((24+J*8)*K,(32+Row*7-J%2*4)*K,(32+J*8)*K,(32+Row*7-(J+1)%2*4)*K,Mint,2*K);
    Label(TEXT("江岸谋生记"),72,36,24,Paper);
    Rect(224,20,1,32,Rule);
    Label(FString::Printf(TEXT("第 %d 天"),S.Meta.Day),246,36,20,Paper,112);
    Label(FString::Printf(TEXT("%02d:%02d"),S.Meta.Hour,S.Progress.HalfHour*30),368,36,28,Mint);
    Label(S.Meta.Hour<12?TEXT("早晨"):S.Meta.Hour<18?TEXT("白天"):TEXT("夜晚"),478,36,17,Dim);
    Label(FString::Printf(TEXT("%d 元"),S.Economy.Cash),W-165,36,29,Paper,234,1);
    if (Main) Button(W-136,13,112,46,TEXT("菜单"),A::Menu);
    Label(Location,W*.55f,36,18,Dim,243,.5f);
    Rect(0,Bottom,W,128,Ink);
    const TCHAR* Names[]={TEXT("体力"),TEXT("精力"),TEXT("心情"),TEXT("饱腹")};
    for (int I=0;I<4;++I)
    {
        const auto Stat=P->Life->Vitals.Get(static_cast<JiangAn::EStatKind>(I));
        const float Span=(W-32)/4,X=24+Span*I;
        const float Bar=Span-168;
        auto Tint=Stat.IsWarning()?Red:Mint;
        if (Stat.IsWarning()) Tint.A=.8f+.2f*FMath::Sin(5*GetWorld()->GetTimeSeconds());
        Label(Names[I],X,Bottom+28,17,Paper);
        Rect(X+48,Bottom+25,Bar,7,Raised);
        Rect(X+48,Bottom+25,Bar*Stat.Value/Stat.Cap,7,Tint);
        Label(FString::Printf(TEXT("%d"),Stat.Value),X+Span-74,Bottom+28,22,Tint,54,1);
        Label(FString::Printf(TEXT("/ %d"),Stat.Cap),X+Span-68,Bottom+28,15,Dim);
    }

    if (Main)
    {
        const float Span=(W-36)/5;
        const int Closest=P->Nearby(false);
        const FString Talk=Interior?(P->Room==Gym?TEXT("1   健身训练"):TEXT("1   阅览区读书")):Focus!=INDEX_NONE?FString::Printf(TEXT("1   %s  ·  互动"),Stops[Focus].Title):
            FString::Printf(TEXT("1   前往%s"),Stops[Closest].Title);
        Button(24,Bottom+58,Span-12,52,Talk,A::Talk,0,true);
        Button(24+Span,Bottom+58,Span-12,52,Interior?TEXT("2   返回街道"):TEXT("2   街区导览"),A::Places);
        Button(24+Span*2,Bottom+58,Span-12,52,Late?TEXT("3   已到 23 点"):TEXT("3   等半小时"),A::Wait,0,false,!Late);
        Button(24+Span*3,Bottom+58,Span-12,52,TEXT("4   消息与提示"),A::Journal);
        Button(24+Span*4,Bottom+58,Span-12,52,TEXT("5   存档与读档"),A::Slots);

        // Draw the nearest sign first, then cull overlaps before registering hit areas.
        TArray<FBox2D> Signs;
        for (int J=-1;!Interior && J<int32(UE_ARRAY_COUNT(Stops));++J)
        {
            if ((J==-1 && Focus==INDEX_NONE) || (J>=0 && J==Focus)) continue;
            const int I=J==-1?Focus:J;
            const FVector At=Project(Stops[I].Pos+FVector(0,0,I==Focus?250:195),true);
            const float X=At.X/K-65,Y=At.Y/K-23;
            if (X<12 || X>W-142 || Y<82 || Y>Bottom-114) continue;
            FBox2D Box(FVector2D(X-4,Y-4),FVector2D(X+134,Y+50));
            if (Signs.ContainsByPredicate([&](const FBox2D& B){return Box.Intersect(B);})) continue;
            Signs.Add(Box);
            Button(X,Y,130,46,Stops[I].Title,A::Go,I,I==Focus);
            Rect(X+62,Y+46,6,6,I==Focus?Gold:Mint);
        }
        FString Hint;
        if (Late) Hint=TEXT("23 点了，该回住处了。点这里前往旅社");
        else if (S.Vitals.Food==0) Hint=TEXT("肚子空了，先去吃点东西。点这里前往面馆");
        else if (S.Vitals.Energy==0 || S.Vitals.Mood==0) Hint=TEXT("去江边走走吧。点这里前往公园");
        else if (S.Vitals.Focus.Get(0)==0) Hint=TEXT("歇一会儿再忙。点这里前往旅社");
        const bool Moving=P->bWalking && P->Destination!=INDEX_NONE;
        const bool Message=P->NoticeTime>0;
        if (Moving || Message || !Hint.IsEmpty())
        {
            const FString Text=Moving?FString::Printf(TEXT("正前往 %s    ·    点击停止"),Stops[P->Destination].Title):
                Message?P->Notice:Hint;
            const int To=Late?Inn:S.Vitals.Food==0?Noodles:S.Vitals.Energy==0 || S.Vitals.Mood==0?Park:Inn;
            Button(W*.5f-305,Bottom-58,610,46,Text,Moving?A::Close:Message?A::Journal:A::Go,To);
            Rect(W*.5f-305,Bottom-51,4,32,Mint);
        }
    }
    else
    {
        const float X=W-544,L=X+24,Y=84;
        Card(X,Y,520,Bottom-Y-12,Tile);
        Rect(X,102,4,32,Mint);
        const auto Name=Drawn==Pnl::Places?TEXT("街区导览"):Drawn==Pnl::Action && Focus!=INDEX_NONE?Stops[Focus].Title:
            Drawn==Pnl::Journal?TEXT("消息与提示"):Drawn==Pnl::Slots?TEXT("存档与读档"):
            Drawn==Pnl::Confirm?TEXT("确认操作"):TEXT("江岸菜单");
        Label(Name,L,119,28,Paper);
        Button(X+406,96,90,46,TEXT("返回"),A::Close);
        Rect(L,154,472,1,Rule);
        Label(TEXT("右键或 Q 返回    ·    当前行动已暂停"),30,Bottom+93,17,Dim);
        if (P->NoticeTime>0) Label(P->Notice,30,Bottom+36+19,17,Paper,660);
        if (Drawn==Pnl::Places)
        {
            Label(TEXT("选一个目的地，步行到达后选择行动。"),L,181,17,Dim);
            const TCHAR* Kind[]={TEXT("接班"),TEXT("闲聊"),TEXT("吃面"),TEXT("游园与晨练"),TEXT("住宿"),TEXT("健身"),TEXT("二楼读书")};
            static_assert(UE_ARRAY_COUNT(Kind)==UE_ARRAY_COUNT(Stops));
            for (int I=0;I<UE_ARRAY_COUNT(Stops);++I)
            {
                const auto D=FVector::Dist2D(P->GetActorLocation(),Stops[I].Pos);
                const FString Distance=Focus==I?TEXT("已到达"):FString::Printf(TEXT("%.1f 米"),D/100);
                Button(L,202+I*52,472,46,FString::Printf(TEXT("%d    %s     /     %s      ·      %s"),I+1,Stops[I].Title,Kind[I],*Distance),A::Go,I);
            }
        }
        else if (Drawn==Pnl::Slots)
        {
            Label(P->bOwnSlot?TEXT("保存后，旅社过夜会更新所选存档。"):TEXT("读取旅程继续游戏，或点返回从头开始。"),L,182,17,Dim);
            for (int I=0;I<3;++I)
            {
                const auto& Info=P->Saves[I];
                const float Top=206+I*112;
                Rect(L,Top,472,102,Ink);
                const bool Active=P->bOwnSlot && I==P->ActiveSlot;
                Label(FString::Printf(TEXT("旅程 0%d%s"),I+1,Active?TEXT("  ·  当前"):TEXT("")),L+12,Top+22,18,Active?Mint:Paper);
                Label(Info.Summary,L+457,Top+22,17,Dim,305,1);
                Button(L+12,Top+44,217,46,Info.Exists?TEXT("覆盖保存"):TEXT("保存到这里"),A::Save,I,false,Info.CanWrite);
                Button(L+241,Top+44,219,46,TEXT("读取进度"),A::Load,I,false,Info.CanRead);
            }
            Label(TEXT("1 至 3 读取对应旅程    ·    4 至 6 保存到对应位置"),L,552,15,Dim);
        }
        else if (Drawn==Pnl::Confirm)
        {
            const bool Save=P->Pending==A::Save, Quit=P->Pending==A::Quit;
            const bool Existing=P->Saves[P->Selected].Exists;
            Label(Quit?TEXT("退出游戏？"):FString::Printf(TEXT("%s旅程 0%d？"),
                Save?(Existing?TEXT("覆盖"):TEXT("保存到")):TEXT("读取"),P->Selected+1),L,214,25,Paper);
            Label(Quit?TEXT("退出前请确保已保存。"):P->Saves[P->Selected].Summary,L,269,20,Mint,460);
            Label(FString::Printf(TEXT("当前    第 %d 天  %02d:%02d     %d 元"),S.Meta.Day,S.Meta.Hour,S.Progress.HalfHour*30,S.Economy.Cash),L,316,18,Dim);
            Label(Save?(Existing?TEXT("此位置的旧进度将被替换。"):TEXT("将创建一个新存档。")):TEXT("尚未保存的进度将丢失。"),L,378,18,Paper);
            Button(L,456,226,54,TEXT("取消"),A::Close);
            Button(L+238,456,234,54,Quit?TEXT("确认退出"):Save?TEXT("确认保存"):TEXT("确认读取"),A::Confirm,0,true);
        }
        else if (Drawn==Pnl::Journal)
        {
            Label(TEXT("本次旅程    /    最近消息"),L,181,17,Mint);
            if (P->Journal.IsEmpty()) Label(TEXT("还没有消息。"),L,238,18,Dim);
            const int Start=P->JournalPage*7;
            for (int I=0;I<7 && I+Start<P->Journal.Num();++I)
            {
                Label(P->Journal[I+Start],L,222+I*45,17,I==0?Paper:Dim,470);
                Rect(L,244+I*45,472,1,Rule);
            }
            Button(L,510,110,46,TEXT("上页"),A::JournalPage,-1,false,Start>0);
            Button(L+120,510,110,46,TEXT("下页"),A::JournalPage,1,false,Start+7<P->Journal.Num());
            Button(L+240,510,232,46,Late?TEXT("前往江湾旅社"):TEXT("查看可以前往的地点"),Late?A::Go:A::Places,Inn);
        }
        else if (Drawn==Pnl::Action && Focus!=INDEX_NONE)
        {
            const int Price=JiangAn::FDataTable::Get().FindItem(TEXT("I01"))->Price;
            const int Rent=JiangAn::FDataTable::Get().Rules().InnPrice;
            const TCHAR* MainChoice[]={TEXT("接下这班活"),TEXT("和陈伯闲聊"),TEXT("点一碗面"),TEXT("沿江散步"),TEXT("确认过夜并保存"),
                Interior?TEXT("开始健身"):TEXT("进入健身房"),Interior?TEXT("开始阅读"):TEXT("进入书局二楼")};
            static_assert(UE_ARRAY_COUNT(MainChoice)==UE_ARRAY_COUNT(Stops));
            FString Details;
            bool Enabled=!Late || Focus==Inn;
            if (Focus==Dock)
            {
                Details=TEXT("工资当天到账，每天只结算一班。");
                if (S.Progress.SettledDay==S.Meta.Day || P->ShiftClosed()) Enabled=false;
            }
            if (Focus==Chen)
            {
                Details=TEXT("精力 -2    心情 +5    每天可增加一次好感");
                if (P->LastChat==S.Meta.Day) { Details=TEXT("今天已经聊过了，明天再来吧。"); Enabled=false; }
                else if (S.Vitals.Focus.Get(0)<2) { Details=TEXT("精力不足，先歇一歇。"); Enabled=false; }
            }
            if (Focus==Noodles)
            {
                Details=FString::Printf(TEXT("饱腹 +30    餐后余额 %d 元"),S.Economy.Cash-Price);
                if (S.Economy.Cash<Price) { Details=TEXT("现金不足，可以去货栈问问。"); Enabled=false; }
            }
            if (IsBuilding(Focus))
            {
                Details=Interior?P->TrainingInfo:Focus==Gym?TEXT("免费   ·   健身 1 小时，提高体力上限"):TEXT("免费   ·   读书 1 小时，提高精力上限");
                if (Interior && P->TrainingGain<=0) Enabled=false;
            }
            if (Focus==Park) Details=FString(TEXT("晨练   /   "))+P->TrainingInfo;
            if (Focus==Inn) Details=FString::Printf(TEXT("次日 07:00    余额 %d 元    存档 0%d"),
                S.Economy.Cash-(S.Economy.Cash>=Rent?Rent:0),P->ActiveSlot+1);
            if (Late && Focus!=Inn) Details=TEXT("已停止营业，请前往江湾旅社。");
            Label(P->Prompt(Focus),L,193,21,Paper,471);
            Label(Details,L,235,17,Mint,470);
            Button(L,271,472,56,FString::Printf(TEXT("1    %s"),MainChoice[Focus]),A::Do,0,true,Enabled);
            Button(L,340,472,50,TEXT("2    在这里等半小时"),A::Wait,0,false,!Late);
            if (Focus==Chen && !Late)
            {
                Button(L,402,230,50,TEXT("3    打听工作"),A::Ask,Dock);
                Button(L+242,402,230,50,TEXT("4    问路去吃面"),A::Ask,Noodles);
            }
            else if (Focus==Park && !Late)
                Button(L,402,472,50,TEXT("3    晨练   ·   半小时   /   体力 -4"),A::Train,0,false,P->TrainingGain>0);
            else if (Interior)
                Button(L,402,472,50,TEXT("3    返回街道"),A::LeaveRoom);
            else if (Focus!=Inn)
                Button(L,402,472,50,Late?TEXT("前往旅社"):TEXT("去别的地方"),Late?A::Go:A::Places,Inn);
            else Button(L,402,472,50,TEXT("另选存档位置"),A::Slots);
            Button(L,481,472,50,Interior?TEXT("继续在室内走走"):TEXT("离开"),A::Close);
        }
        else
        {
            Label(TEXT("点地面行走，点地点牌自动前往。"),L,188,18,Mint);
            Label(TEXT("WASD 移动    滚轮缩放    方向键调整镜头"),L,225,17,Dim);
            Label(TEXT("E 互动    J 消息    F5 保存    F9 读档"),L,258,17,Dim);
            Button(L,301,472,52,TEXT("继续游戏"),A::Close,0,true);
            Button(L,366,472,52,TEXT("存档与读档"),A::Slots);
            Button(L,431,472,52,TEXT("消息与提示"),A::Journal);
            Button(L,496,472,52,TEXT("退出游戏"),A::Quit);
        }
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayUITest"))) TestUI(P);
}

// Replay the rendered button hit regions against an isolated set of slots.
void AQuayHUD::TestUI(AQuayWalker* P)
{
    auto Fail=[&]()
    {
        UE_LOG(LogTemp,Error,TEXT("QUAY UI FAIL step=%d"),UITestStep);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if (P->bWalking)
    {
        if (++UIFrames>600) Fail();
        return;
    }
    if (++UIFrames>28) UIFrames=1;
    auto Press=[&](A Action,int Index=0)
    {
        for (const auto& B:Buttons)
        {
            if (B.Action==Action && B.Index==Index)
            {
                const auto C=B.Bounds.GetCenter();
                Click(C.X,C.Y);
                return;
            }
        }
        Fail();
    };
    auto Check=[&](bool Ok){ if (!Ok) Fail(); };
    const auto& S=P->Life->Snapshot();
    if (UITestStep==0 && Drawn==Pnl::Slots) { Press(A::Close); return; }
    if (UIFrames==24 && FParse::Param(FCommandLine::Get(),TEXT("QuayCapture")))
    {
        const TCHAR* Name=UITestStep==0?TEXT("Street"):UITestStep==2?TEXT("Work"):
            UITestStep==8?TEXT("Slots"):UITestStep==12?TEXT("Journal"):UITestStep==15?TEXT("Chen"):UITestStep==19?TEXT("Inn"):
            UITestStep==29?TEXT("Guide"):UITestStep==30?TEXT("Park"):UITestStep==34?TEXT("Gym"):
            UITestStep==40?TEXT("Library"):UITestStep==53?TEXT("Quota"):nullptr;
        if (Name) FScreenshotRequest::RequestScreenshot(FString(TEXT("QuayUI"))+Name,false,false);
    }
    if (UIFrames<28) return;
    UIFrames=0;
    switch (UITestStep++)
    {
    case 0:
        Check(Buttons.ContainsByPredicate([](const FQuayButton& Item){return Item.Action==A::Go && Item.Index==Dock;}));
        Press(A::Go,Dock);
        break;
    case 1: Check(Drawn==Pnl::Action); break;
    case 2: Check(P->Nearby()==Dock && S.Economy.Cash==40); Press(A::Do); break;
    case 3: Check(S.Economy.Cash==136); Press(A::Slots); break;
    case 4: Press(A::Save,1); break;
    case 5: Press(A::Confirm); break;
    case 6: Press(A::Wait); break;
    case 7: Check(S.Progress.HalfHour==1); Press(A::Slots); break;
    case 8: Press(A::Load,1); break;
    case 9: Press(A::Confirm); break;
    case 10: Check(S.Progress.HalfHour==0 && S.Economy.Cash==136); Press(A::Journal); break;
    case 11: Check(Drawn==Pnl::Journal); break;
    case 12: Press(A::Close); break;
    case 13: Press(A::Places); break;
    case 14: Press(A::Go,Chen); break;
    case 15: Press(A::Ask,Noodles); break;
    case 16: Check(P->Bond==0 && P->Nearby()==Noodles); Press(A::Do); break;
    case 17: Check(S.Economy.Cash==124); Press(A::Places); break;
    case 18: Press(A::Go,Inn); break;
    case 19: Press(A::Close); break;
    case 20: Check(S.Meta.Day==1 && S.Economy.Cash==124); Press(A::Talk); break;
    case 21: Press(A::Do); break;
    case 22:
        Check(S.Meta.Day==2 && S.Economy.Cash==104 && P->ActiveSlot==1);
        {
            const FVector At=Project(P->GetActorLocation()+FVector(-180,0,0));
            Click(At.X,At.Y);
            Check(P->bWalking && P->Destination==INDEX_NONE);
        }
        break;
    case 23:
        Check(P->GetActorLocation().X<130);
        Press(A::Slots); break;
    case 24: Press(A::Save,2); break;
    case 25: Press(A::Close); break;
    case 26: Check(P->ActiveSlot==1); Press(A::Save,2); break;
    case 27: Press(A::Confirm); break;
    case 28:
        Check(P->ActiveSlot==2 && S.Meta.Day==2 && S.Economy.Cash==104);
        Press(A::Places); break;
    case 29: Press(A::Go,Park); break;
    case 30: Press(A::Train); break;
    case 31:
        Check(S.Vitals.EnergyCap==101 && S.Vitals.Energy==96 && S.Meta.Hour==7 && S.Progress.HalfHour==1);
        Press(A::Places); break;
    case 32: Press(A::Go,Gym); break;
    case 33: Press(A::Do); break;
    case 34: Check(P->Room==Gym); Press(A::Talk); break;
    case 35: Press(A::Do); break;
    case 36:
        Check(S.Vitals.EnergyCap==103 && S.Vitals.Energy==90 && S.Progress.EnergyGain==3 && S.Meta.Hour==8);
        Press(A::Places); break;
    case 37: Check(P->Room==INDEX_NONE && P->Nearby()==Gym); Press(A::Places); break;
    case 38: Press(A::Go,Books); break;
    case 39: Press(A::Do); break;
    case 40:
    {
        Check(P->Room==Books);
        const FVector Spot=Project(Origin(Books)+FVector(-40,60,0));
        Click(Spot.X,Spot.Y);
        Check(P->bWalking);
        break;
    }
    case 41: Check(FVector::Dist2D(P->GetActorLocation(),Origin(Books)+FVector(-40,60,0))<5); Press(A::Talk); break;
    case 42: Press(A::Do); break;
    case 43: Check(S.Vitals.FocusCap==102 && S.Meta.Hour==9); Press(A::Talk); break;
    case 44: Press(A::Do); break;
    case 45: Check(S.Vitals.FocusCap==104 && S.Progress.FocusGain==4 && S.Vitals.Focus.Get(0)==80); Press(A::Slots); break;
    case 46: Press(A::Save,2); break;
    case 47: Press(A::Confirm); break;
    case 48: Press(A::Places); break;
    case 49: Check(P->Room==INDEX_NONE); Press(A::Slots); break;
    case 50: Press(A::Load,2); break;
    case 51: Press(A::Confirm); break;
    case 52:
        Check(P->Room==Books && FVector::Dist2D(P->GetActorLocation(),Origin(Books)+FVector(-40,60,0))<6);
        Press(A::Talk); break;
    case 53:
        Check(!P->TrainingGain && !Buttons.ContainsByPredicate([](const FQuayButton& Item){return Item.Action==A::Do;}));
        P->Act(A::Do); break;
    case 54:
        Check(S.Meta.Hour==10 && S.Progress.HalfHour==1 && S.Vitals.Focus.Get(0)==80 && S.Progress.Training[2]==2);
        Press(A::LeaveRoom); break;
    case 55:
        Check(P->Room==INDEX_NONE && P->Nearby()==Books && S.Economy.Cash==104);
        Press(A::Places); break;
    case 56: Press(A::Go,Gym); break;
    case 57: Press(A::Do); break;
    case 58: Press(A::Talk); break;
    case 59: Check(P->TrainingGain==2); Press(A::Do); break;
    case 60: Press(A::Talk); break;
    case 61: Check(P->TrainingGain==1); Press(A::Do); break;
    case 62: Check(S.Progress.EnergyGain==6 && S.Vitals.EnergyCap==106); Press(A::Places); break;
    case 63: Press(A::Places); break;
    case 64: Press(A::Go,Park); break;
    case 65:
        Check(P->TrainingGain==0 && S.Progress.Training[1]==1);
        P->Act(A::Train);
        break;
    case 66:
        Check(S.Vitals.Energy==78 && S.Meta.Hour==12 && S.Progress.HalfHour==1 && S.Progress.Training[1]==1);
        UE_LOG(LogTemp,Display,TEXT("QUAY UI PASS: day=%d cash=%d rooms=2 stamina=106 focus=104"),S.Meta.Day,S.Economy.Cash);
        FPlatformMisc::RequestExit(false);
        break;
    }
}

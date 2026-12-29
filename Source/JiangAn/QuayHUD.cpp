#include "RiverMode.h"
#include "TownStage.h"
#include "Camera/CameraComponent.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "QuayStops.h"
#include "QuayEndings.h"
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
    const auto& Config=JiangAn::FDataTable::Get().Rules();
    const bool Interior=IsBuilding(P->Room);
    const bool AtHome=IsHome(P->Room);
    const TCHAR* Location=Drawn==Pnl::Pier?TEXT("东翼钓场"):P->bRoad?TEXT("滨江环线"):AtHome?(P->Room==Terrace?TEXT("云栖阁楼  /  二楼露台"):*P->Life->Assets.House(UnitOf(P->Room))->Name):P->Room==Books?TEXT("索道书局  /  二楼阅览区"):P->Room==Gym?TEXT("半坡健身房"):TEXT("滨江步道");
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

    const bool TestPhoto=FParse::Param(FCommandLine::Get(),TEXT("QuayStageTest"));
    if (Drawn==Pnl::Portrait)
    {
        if (P->bTakingShot)
        {
            if (P->bShotQueued)
            {
                FScreenshotRequest::RequestScreenshot(P->ShotPath,false,false);
                P->bShotQueued=false;
                return;
            }
            if (FScreenshotRequest::IsScreenshotRequested()) return;
            P->bShotSaved=IFileManager::Get().FileSize(*P->ShotPath)>0;
            P->bTakingShot=false;
        }
        const auto& Photo=P->Town->Photo;
        const auto& Pose=P->Town->Studio;
        const TCHAR* Scenes[]={TEXT("船厂"),TEXT("江景"),TEXT("茶坊")};
        const TCHAR* Poses[]={TEXT("站立"),TEXT("行走"),TEXT("跑步"),TEXT("侧身")};
        Rect(0,0,W,74,Ink);
        Label(TEXT("旅人留影"),28,36,26,Paper);
        Rect(169,21,1,31,Rule);
        for (int I=0;I<3;++I)
            Button(196+116*I,14,106,46,Scenes[I],A::Scene,I,I==Photo.Backdrop);
        Label(FString::Printf(TEXT("镜头   %.0f°     /     %.1f ×"),Photo.Yaw,Photo.Zoom),W-184,37,19,Mint,268,1);
        Button(W-151,14,126,46,TEXT("返回"),A::Close);
        const float Y=H-94;
        Rect(0,Y,W,94,Ink);
        for (int I=0;I<4;++I)
            Button(24+104*I,Y+21,96,52,Poses[I],A::Pose,I,I==Pose.StudioPose);
        const float Center=W*.56f;
        Button(Center-191,Y+21,92,52,TEXT("向左"),A::Rotate,-1,false,Photo.Yaw>-Photo.MaxYaw);
        Button(Center-91,Y+21,92,52,TEXT("向右"),A::Rotate,1,false,Photo.Yaw<Photo.MaxYaw);
        Button(Center+9,Y+21,92,52,TEXT("拉远"),A::Lens,-1,false,Photo.Zoom>Photo.MinZoom);
        Button(Center+109,Y+21,92,52,TEXT("推近"),A::Lens,1,false,Photo.Zoom<Photo.MaxZoom);
        Button(W-244,Y+21,220,52,TEXT("F    保存照片"),A::Snap,0,true);
        for (int I:{-1,1}) for (int J:{-1,1})
        {
            const float X=W*.5f+I*W*.445f,T=(Y+74)*.5f+J*(Y-144)*.5f;
            Rect(X-(I>0?28:0),T,30,2,Paper);
            Rect(X,T-(J>0?28:0),2,30,Paper);
        }
        if (!P->ShotPath.IsEmpty())
        {
            Card(62,Y-85,462,42,Ink);
            Label(P->bShotSaved?
                TEXT("已保存到 Saved / Screenshots，不占背包"):TEXT("保存失败，请检查截图目录"),
                78,Y-64,18,Mint,430);
        }
        if (TestPhoto) TestStage(P);
        return;
    }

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
    Label(P->Raining()?TEXT("雨天"):S.Meta.Hour<12?TEXT("早晨"):S.Meta.Hour<18?TEXT("白天"):TEXT("夜晚"),478,36,17,Dim);
    Label(FString::Printf(TEXT("%d 元"),S.Economy.Cash),W-165,36,29,Paper,Main?156:234,1);
    if (Main) Button(W-442,13,132,46,TEXT("V  车与宠物"),A::Travel);
    if (Main) Button(W-136,13,112,46,TEXT("菜单"),A::Menu);
    if (Main && !P->bRoad) Button(W-562,13,110,46,TEXT("G  生活"),A::Activities,INDEX_NONE);
    Label(Location,Main?W*.48f:W*.55f,36,18,Dim,Main?180:243,.5f);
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

    if (Main && !P->bRoad && P->Life->Story.Prompt())
        Button(W-340,86,316,48,TEXT("故事有了进展  ·  查看结局选项"),A::Chapter,0,true);
    if (Main && P->bRoad)
    {
        if (!P->bDriving && P->RoadAt>=P->Life->Assets.RoadLength-150)
            Button(W-244,93,220,52,TEXT("F   东翼钓场"),A::Pier,0,true);
        const auto& Assets=P->Life->Assets;
        const auto Car=Assets.Car();
        const bool North=P->RoadAt<=150,South=P->RoadAt>=Assets.RoadLength-150;
        const float Span=(W-36)/7,Y=Bottom+58;
        const bool Drive=P->bDriving;
        Button(24,Y,Span-12,52,Drive?TEXT("E  停车下车"):TEXT("E  上车"),A::Board,0,true,Drive || P->AtVehicle());
        Button(24+Span,Y,Span-12,52,TEXT("北桥头 · 装货"),A::HeadTo,1);
        Button(24+Span*2,Y,Span-12,52,TEXT("南桥头 · 交付"),A::HeadTo,2);
        Button(24+Span*3,Y,Span-12,52,TEXT("空格  停下"),A::HeadTo,0);
        Button(24+Span*4,Y,Span-12,52,Drive?TEXT("R  掉头"):TEXT("找到我的车"),Drive?A::UTurn:A::HeadTo,Drive?0:3,false,Car.Row!=nullptr);
        Button(24+Span*5,Y,Span-12,52,TEXT("存档与读档"),A::Slots);
        Button(24+Span*6,Y,Span-12,52,TEXT("返回街区"),A::BackToStreet,0,false,!Drive && (North || South));
        Card(24,90,344,93,Tile);
        Label(Drive?FString::Printf(TEXT("%s    载货 %d / %d 箱"),*Car.Row->Name,Car.Cargo,Car.Capacity()):TEXT("沿江步行    两端可返回街区"),42,115,20,Paper,310);
        Label(TEXT("北"),42,154,16,Mint);
        Rect(72,152,244,4,Raised);
        if (Car.Row) Rect(70+244.f*Car.Distance/Assets.RoadLength,147,5,14,Gold);
        Rect(68+244.f*P->RoadAt/Assets.RoadLength,150,9,8,Mint);
        Label(TEXT("南"),328,154,16,Mint);
        if (Drive && North)
        {
            Button(W-236,91,212,48,P->bCargo?TEXT("收起"):TEXT("货栈  /  调整货物"),A::Freight,0,true);
            if (P->bCargo)
            {
                const float X=W-376;
                Card(X,150,352,224,Tile);
                Label(FString::Printf(TEXT("选装箱数    本车限载 %d 箱"),Car.Capacity()),X+18,175,18,Paper);
                for (int I=0;I<8;++I)
                    Button(X+16+81*(I%4),198+49*(I/4),76,43,FString::FromInt(I+1),A::Cargo,I+1,I+1==Car.Cargo,I<Car.Capacity());
                Button(X+16,300,320,44,TEXT("退回全部货物"),A::Cargo,0,false,Car.Cargo>0);
            }
        }
        if (Drive && South && Car.Cargo)
            Button(W-274,91,250,52,FString::Printf(TEXT("交货结算    ·    %.1f 小时"),Assets.DeliveryTime(Config.DeliveryHalfHours)*.5),A::DropOff,0,true);
        Card(W*.5f-344,Bottom-60,688,46,Tile);
        Label(P->NoticeTime>0?P->Notice:Drive?TEXT("W / S 前进与倒车    A / D 换道    点击桥头自动行驶，靠近尽头请减速"):
              TEXT("点击桥头自动步行    ·    在车旁按 E 上车    ·    V 查看车行与宠物"),
              W*.5f,Bottom-37,18,P->NoticeTime>0?Gold:Paper,654,.5f);
    }
    else if (Drawn==Pnl::Pier)
    {
        const auto& Jobs=P->Life->Activities;
        const auto& G=Jobs.Line(JiangAn::EActivity::Fish);
        const auto& Rules=G.Fishery;
        const auto Gear=Jobs.PierStatus();
        const auto& Angler=*P->Life->Relations.Get(TEXT("angler"));
        const bool Moving=P->Berth!=P->TargetBerth;
        const bool Can=!Moving && !P->bCasting;
        const bool Counter=P->Berth==0;
        const float X=W-452,L=X+20,Y=82;
        Card(X,Y,432,496,Tile);
        Label(Counter?FString(TEXT("东翼  /  渔具亭")):FString::Printf(TEXT("%s  /  %d 号钓位"),P->Berth<=4?TEXT("平台"):TEXT("栈桥"),P->Berth),L,Y+34,25,Paper,282);
        Button(X+315,Y+13,97,44,TEXT("回桥头"),A::Close);
        Rect(L,Y+68,392,1,Rule);
        Label(FString::Printf(TEXT("%s     %s     普通饵 %d 次"),Gear.Ticket?TEXT("今日已购票"):TEXT("未买日票"),
            Gear.Rented?TEXT("租竿在手"):Gear.OldRod?TEXT("自有旧竿"):TEXT("未领竿"),Gear.Bait),L,Y+92,18,Mint,391);
        if (Counter)
        {
            Button(L,Y+115,188,46,FString::Printf(TEXT("1   日票  %d 元"),Rules.Ticket),A::Ticket,0,false,Can && !Gear.Ticket);
            Button(L+201,Y+115,190,46,Gear.Rented?FString::Printf(TEXT("2   还竿退 %d 元"),Rules.Deposit):
                FString::Printf(TEXT("2   租 %d  押 %d"),Rules.Rental,Rules.Deposit),A::Rod,0,false,Can && (Gear.Rented || (Gear.Ticket && !Gear.OldRod)));
            Button(L,Y+171,391,45,FString::Printf(TEXT("3    普通饵  %d 元  /  %d 次"),Rules.Pack,Rules.Uses),A::Bait,0,false,Can && Gear.Ticket && !Gear.Bait);
            Label(TEXT("卖一条  /  其余可带走陈列"),L,Y+242,17,Dim);
            int Col=0;
            for (int Id:{21,22,24,25})
            {
                const auto& Key=JiangAn::FHomeSystem::Exhibit(Id)->Key;
                Button(L+99*Col++,Y+263,94,44,FString::Printf(TEXT("%s %d元"),*P->Life->Items.Find(Key)->Name,Rules.Buyback[Id-21]),
                    A::SellFish,Id,false,Can && P->Life->Items.Count(Key)>0);
            }
            Button(L,Y+324,188,43,TEXT("E   和老板聊聊"),A::PierChat,0,false,Can && !Late);
            Button(L+201,Y+324,190,43,TEXT("帮忙  1 小时"),A::PierHelp,0,false,Can && !Late);
        }
        else
        {
            Label(FString::Printf(TEXT("江鱼图鉴   %d / 4      1 小时     心情 +%d"),Jobs.FishCount(),G.Actions[3].Mood),L,Y+140,19,Paper,388);
            Button(L,Y+169,391,47,P->bShrimp?FString::Printf(TEXT("活虾  %d 元 / 竿     切换普通饵"),G.Actions[3].Fee):
                TEXT("普通饵     切换活虾"),A::Shrimp,0,false,Can);
            Label(Gear.OldRod?FString::Printf(TEXT("旧竿  ·  雨天用活虾，成功后 %d%% 为江团"),Rules.RareChance):
                TEXT("雨天或夜间可用活虾钓鲶鱼"),L,Y+243,17,Dim,390);
            Rect(L,Y+275,390,16,Raised);
            Rect(L+3.9f*((100-Gear.Chance)/2),Y+275,3.9f*Gear.Chance,16,Mint);
            if (P->bCasting) Rect(L+3.9f*P->Pointer(),Y+268,5,30,Paper);
            Button(L,Y+315,391,53,P->bCasting?TEXT("F    起竿"):TEXT("F    下竿"),A::CastRod,0,true,!Moving && !Late);
        }
        const auto* Event=Angler.Person->Events.IsValidIndex(Angler.Stage)?&Angler.Person->Events[Angler.Stage]:nullptr;
        const FString Task=Event?FString::Printf(TEXT("支线 %d / 5    %s    好感 %d / %d"),Angler.Stage+1,*Event->Scene,Angler.Score(),Event->Minimum):FString(TEXT("钓场故事已完成  ·  旧竿已领取"));
        Button(L,Y+384,391,45,Task,A::PierStory,0,false,Can && Event);
        Label(Moving?FString(TEXT("正走向目的地…")):P->PierNote.IsEmpty() && Event?Event->Summary:P->PierNote,L,Y+458,18,Gold,391);
        Card(24,92,313,46,Ink);
        Label(TEXT("平台 1–4    栈桥 5–8    ← → 换位"),41,115,17,Paper,280);
        const auto First=S.Assets.find("r4.pier.first");
        Card(24,143,313,40,Ink);
        Label(First!=S.Assets.end() && First->second==S.Meta.Day?FString(TEXT("今天的首次钓获已记录")):
            FString::Printf(TEXT("今日首条鱼  ·  敬重 +%d，受日上限限制"),Rules.Respect),41,163,17,Mint,280);
        const float Step=(W-40)/9.f;
        for (int I=0;I<=8;++I)
            Button(24+Step*I,Bottom+59,Step-9,51,!I?FString(TEXT("渔具亭")):FString::Printf(TEXT("%s %d"),I<=4?TEXT("平台"):TEXT("栈桥"),I),A::Berth,I,P->TargetBerth==I,Can);
    }
    else if (Drawn==Pnl::Routes)
    {
        const float X=(W-970)*.5f,Y=(Bottom-486+72)*.5f,L=X+26,R=L+477;
        const auto& Story=P->Life->Story;
        const auto& C=JiangAn::FDataTable::Get().Contacts().Story;
        const int32 Active=Story.Flag("r4.market.stall"),Sold=Story.Flag("r4.market.sold");
        Card(X,Y,970,486,Tile);
        Label(TEXT("沿江行程"),L,Y+39,28,Paper);
        Label(FString::Printf(TEXT("图鉴  %d / 47    ·    %d 周目"),Story.AlbumCount(),S.Meta.Playthrough),L+220,Y+39,18,Mint);
        Button(X+800,Y+14,146,48,TEXT("回到这一章"),A::Close);
        Rect(L,Y+76,918,1,Rule);
        Label(TEXT("过江  /  滨江公园"),L,Y+106,21,Paper);
        const TCHAR* Ways[]={TEXT("步行过桥  免费"),TEXT("索道  4 元"),TEXT("L3  2 元")};
        for (int I=0;I<3;++I)
            Button(L+149*I,Y+139,142,48,Ways[I],A::Crossing,I,(Story.Flag("r4.transit")&(1<<I))!=0);
        Button(L,Y+196,439,42,TEXT("山顶观景台    /    看江半小时"),A::Lookout);
        Label(TEXT("二周目  /  归来的人"),L,Y+266,21,Paper);
        const TCHAR* HiddenNames[]={TEXT("周明远"),TEXT("江雪"),TEXT("陈晓")};
        for (int I=0;I<3;++I)
        {
            const int Stop=Story.HiddenStop(I);
            const FString Where=Stop>=0?FString(Stops[Stop].Title):S.Meta.Playthrough==1?FString(TEXT("二周目")):FString(TEXT("已完成"));
            Button(L+149*I,Y+296,142,50,HiddenNames[I],A::HiddenLine,I,false,Stop>=0);
            Label(Where,L+149*I+70,Y+371,16,Dim,136,.5f);
        }
        Rect(R-17,Y+99,1,282,Rule);
        Label(TEXT("夜市  /  江畔集市    17:00 – 23:00"),R,Y+106,21,Paper);
        Button(R,Y+139,210,48,TEXT("EK7 水果   36 元"),A::MarketBatch,0,Active==1,!Active);
        Button(R+223,Y+139,210,48,TEXT("EK8 小吃   36 元"),A::MarketBatch,1,Active==2,!Active);
        Label(FString::Printf(TEXT("每份 %d 元    已售 %d / %d    今日损耗 %d 元"),C.Price,Sold,C.Units,
            C.HotLoss+(Story.Flag("quay.rain")?C.RainLoss:0)),R,Y+222,18,Dim,430);
        Button(R,Y+251,210,52,TEXT("卖一份"),A::MarketBatch,2,true,Active && Sold<C.Units);
        Button(R+223,Y+251,210,52,TEXT("收摊结算"),A::MarketBatch,3,false,Active && Sold>0);
        Label(TEXT("当天限一批，未结算的库存换日失效。"),R,Y+339,17,Dim);
        Label(TEXT("首次收摊后去街坊页找摊主代表领奖。"),R,Y+370,17,Dim);
        Rect(L,Y+400,918,1,Rule);
        Label(P->StoryNote.IsEmpty()?TEXT("点击前往对应地点，到达后再次点击办理。"):P->StoryNote,L,Y+443,20,Mint,910);
    }
    else if (Drawn==Pnl::Chapter)
    {
        using JiangAn::EEnding;
        const auto& Story=P->Life->Story;
        const int32 Choice=P->EndingPick;
        const int32 Ended=int32(Story.Ending());
        const float X=(W-936)*.5f,L=X+26,Y=(Bottom-464+72)*.5f;
        Card(X,Y,936,464,Tile);
        Label(TEXT("这一章"),L,Y+41,29,Paper);
        Label(FString::Printf(TEXT("第 %d 天    手艺 %d    北岸声望 %d    对岸声望 %d"),
            S.Meta.Day,S.Economy.Skill,S.Progress.Reputation[0],S.Progress.Reputation[1]),L+882,Y+41,18,Dim,640,1);
        Rect(L,Y+74,884,1,Rule);
        if (Ended)
        {
            Label(EndingNames[Ended-1],L,Y+115,26,Mint);
            for (int I=0;I<7 && EndingLines[Ended-1][I];++I)
                Label(EndingLines[Ended-1][I],L,Y+167+35*I,20,Paper,876);
            if (S.Meta.Playthrough==1)
            {
                int N=0;
                for (int I=0;I<3;++I) if (I!=P->ActiveSlot)
                    Button(L+260*N++,Y+389,248,52,FString::Printf(TEXT("二周目  →  槽位 0%d"),I+1),
                        A::SecondRun,I,false,P->Saves[I].CanWrite);
            }
            Button(L+653,Y+389,230,52,TEXT("继续生活"),A::Close,0,true);
        }
        else if (Choice)
        {
            Label(EndingNames[Choice-1],L,Y+139,30,Mint);
            Label(Choice==2?TEXT("寄信将支付邮资与路费 300 元。"):Choice==3?TEXT("接下这把扳手，就不好放下了。"):
                Choice==7?TEXT("你要走吗？"):TEXT("你确定要在这里停下来吗？"),L,Y+208,22,Paper);
            Label(TEXT("确认后，本存档的结局将固定。可以读回之前保留的存档。"),L,Y+262,18,Dim);
            Button(L,Y+363,258,56,TEXT("再走走"),A::Close,0,true);
            Button(L+624,Y+363,258,56,Choice==2?TEXT("寄出这封信"):TEXT("就到这里"),A::EndStory);
        }
        else
        {
            const int32 Chapter=Story.Chapter();
            const bool Here=P->Nearby()==Story.Target();
            const bool Two=Here && ((Chapter==3 && S.Assets.count("r4.cross")) || Chapter==4);
            Label(Story.Objective(),L,Y+115,22,Paper,495);
            Label(Story.Reminder()?TEXT("可以在这里停下，也可以再留三十天。"):TEXT("满足条件会解锁选项，结局由你决定。"),L,Y+164,18,Dim);
            Label(P->StoryNote,L,Y+217,18,Mint,500);
            const FString Verb=!Here?FString(TEXT("前往"))+Stops[Story.Target()].Title:Two?
                (Chapter==3?FString(TEXT("留在北岸")):FString(TEXT("独立开摊   840 元"))):FString(TEXT("继续当前任务"));
            Button(L,Y+275,245,54,Verb,A::ContinueQuest,0,true);
            if (Two) Button(L+253,Y+275,248,54,Chapter==3?TEXT("过江看看"):TEXT("投靠老周   300 元"),A::ContinueQuest,1);
            Button(L,Y+334,493,44,TEXT("沿江行程    /    过江、夜市、二周目支线"),A::Routes);
            Button(L,Y+384,245,52,Story.Reminder()?TEXT("再留三十天"):TEXT("再走走"),A::Close);
            Button(L+253,Y+384,248,52,TEXT("存档与读档"),A::Slots);
            for (int I=1;I<=7;++I)
            {
                const bool Ready=Story.Available(static_cast<EEnding>(I));
                const FString Title=FString::Printf(TEXT("%c    %s      %s"),'A'+I-1,EndingNames[I-1],Ready?TEXT("进入"):TEXT("未解锁"));
                Button(L+548,Y+93+(I-1)*50,332,44,Title,A::SelectEnding,I,false,Ready);
            }
        }
    }
    else if (Drawn==Pnl::People)
    {
        const float X=(W-1112)*.5f,Y=(Bottom-470+72)*.5f,L=X+23,R=X+610;
        const auto& Contacts=JiangAn::FDataTable::Get().Contacts();
        const auto& Relations=P->Life->Relations;
        const auto& Person=Contacts.People[P->Contact];
        const auto& B=*Relations.Get(Person.Id);
        Card(X,Y,1112,470,Tile);
        Label(TEXT("街坊"),L,Y+38,27,Paper);
        Label(TEXT("北岸十人   /   对岸十五人"),L+95,Y+38,18,Dim);
        Button(X+993,Y+17,96,44,TEXT("关闭"),A::Close);
        Rect(L,Y+77,1066,1,Rule);
        for (int I=0;I<Contacts.People.Num();++I)
        {
            const auto& C=Contacts.People[I];
            const FString Name=C.Name.Contains(TEXT("（"))?C.Name.Left(C.Name.Find(TEXT("（"))):C.Name;
            Button(L+I%5*110,Y+104+I/5*65,102,54,Name,A::People,I,I==P->Contact);
        }
        Rect(X+583,Y+101,1,340,Rule);
        const bool Here=Focus==Person.Stop;
        Label(Person.Name,R,Y+114,26,Paper,225);
        Label(FString::Printf(TEXT("好感 %d    交情 %d / 5"),B.Score(),Relations.Friendship(Person.Id)),R+475,Y+114,19,Mint,226,1);
        const TCHAR* Axis[]={TEXT("敬重"),TEXT("亲近"),TEXT("亏欠")};
        const int Scores[]={B.Respect,B.Close,B.Debt};
        for (int I=0;I<3;++I)
        {
            Label(FString::Printf(TEXT("%s   %d"),Axis[I],Scores[I]),R+160*I,Y+162,18,Person.Axis==I?Mint:Paper);
            Rect(R+160*I,Y+183,141,5,Raised);
            Rect(R+160*I,Y+183,1.41f*Scores[I],5,Person.Axis==I?Mint:Gold);
        }
        Label(Person.Likes,R,Y+216,17,Dim,473);
        Label(FString::Printf(TEXT("支线  %d / 5     %s"),B.Stage,*Person.Site),R,Y+255,18,Paper,337);
        if (Relations.Romantic(Person.Id)) Label(FString::Printf(TEXT("恋心 %d"),B.Heart),R+469,Y+255,18,Gold,110,1);
        const auto* Next=Person.Events.IsValidIndex(B.Stage)?&Person.Events[B.Stage]:nullptr;
        const bool Open=Next && B.Score()>=Next->Minimum;
        const bool Offer=Person.Id==FName(TEXT("man")) && B.Stage==2;
        const bool Inherit=Person.Id==FName(TEXT("zhou")) && B.Stage==3;
        Label(!Next?FString(TEXT("故事已读完")):Open?Next->Summary:
            FString::Printf(TEXT("下一节需要好感 %d"),Next->Minimum),R,Y+296,19,Dim,474);
        Label(P->Conversation,R,Y+344,20,Mint,472);
        Button(R,Y+391,211,52,Here?FString(TEXT("聊一聊")):FString(TEXT("前往"))+Stops[Person.Stop].Title,A::Chat,0,true);
        const bool Choice=Offer || Inherit;
        const FString Verb=Offer?TEXT("借 100 元"):Inherit?TEXT("接手"):Next && Next->Cash<0?
            FString::Printf(TEXT("继续  ·  花费 %d 元"),-Next->Cash):FString(TEXT("继续故事"));
        Button(R+223,Y+391,Choice?125:250,52,Verb,A::SideStory,0,false,Open && Here);
        if (Choice) Button(R+356,Y+391,117,52,Offer?TEXT("不借"):TEXT("自己开"),A::SideStory,1,false,Open && Here);
        if (Relations.Romantic(Person.Id))
        {
            Button(28,Bottom+58,216,51,TEXT("公园约会  ·  3 小时"),A::GoDate,0,false,!Late);
            Button(255,Bottom+58,148,51,TEXT("求婚"),A::Propose,0,false,B.Heart>=Contacts.Story.Engage);
        }
        else Label(TEXT("左右键切换街坊    N 或右键返回"),26,Bottom+84,18,Dim,388);
        Button(W-670,Bottom+58,307,51,TEXT("帮忙   1 小时  /  体力 −5"),A::Assist,0,false,Here && !Late);
        Button(W-349,Bottom+58,325,51,FString::Printf(TEXT("宴请   半小时  /  %d 元"),Config.HostMeal),
            A::Host,0,false,Here && S.Meta.Hour>=10 && S.Meta.Hour<22);
    }
    else if (Drawn==Pnl::Activities)
    {
        using namespace JiangAn;
        const float X=(W-936)*.5f,Y=(Bottom-462+72)*.5f,L=X+24,R=X+491;
        const auto& Jobs=P->Life->Activities;
        const auto& Items=P->Life->Items;
        const int32 Tab=P->ActivityTab,Unit=AtHome?UnitOf(P->Room):0;
        const auto& G=Jobs.Line(static_cast<EActivity>(Tab));
        const auto& Option=G.Actions[P->RecipeIndex];
        const auto Plot=Jobs.Plot(Unit,P->PlotIndex);
        const bool Farm=Tab==1, Growing=Farm && Plot.Seed, Brew=Tab==3 && Option.Inputs.Num();
        const bool Here=P->AtActivity();
        Card(X,Y,936,462,Tile);
        for (int32 I=0;I<5;++I)
            Button(L+I*153,Y+18,145,45,FString::FromInt(I+1)+TEXT("   ")+Jobs.Line(static_cast<EActivity>(I)).Name,
                   A::Activities,I,I==Tab);
        Button(X+796,Y+18,116,45,TEXT("关闭"),A::Close);
        Rect(L,Y+83,888,1,Rule);
        const TCHAR* Sites[]={TEXT("旅社长租厨房 / 自宅厨房"),TEXT("半山小院 / 云栖阁楼露台"),
            TEXT("滨江公园  /  江边钓点"),TEXT("江畔集市  /  后山步道入口"),TEXT("码头货栈  /  委托板")};
        Label(Sites[Tab],L,Y+112,20,Here?Mint:Paper,421);
        for (int32 I=0;I<G.Actions.Num();++I)
        {
            const auto& Entry=G.Actions[I];
            const FString Title=Entry.Fee?FString::Printf(TEXT("%s   %d 元"),*Entry.Name,Entry.Fee):Entry.Name;
            Button(L+211*(I%2),Y+143+59*(I/2),202,51,Title,A::Recipe,I,I==P->RecipeIndex,!Growing || I==P->RecipeIndex);
        }
        if (Farm && Here)
        {
            for (int32 I=1;I<=Jobs.Plots(Unit);++I)
            {
                const auto Plant=Jobs.Plot(Unit,I);
                Button(L+(I-1)*140,Y+351,133,45,FString::FromInt(I)+TEXT("  ")+
                    (Plant.Seed?G.Actions[Plant.Seed-1].Name:FString(TEXT("空地"))),A::GardenPlot,I,I==P->PlotIndex);
            }
        }
        Rect(X+459,Y+103,1,323,Rule);
        Label(Option.Name,R,Y+119,30,Paper,222);
        Label(Brew?TEXT("制药"):G.Unlock,R+414,Y+119,17,Dim,186,1);
        FString Detail,Effect,Verb;
        int32 Fee=Growing?0:Option.Fee;
        if (Option.Inputs.Num())
        {
            for (const auto& Id:Option.Inputs)
            {
                const auto* Ingredient=Items.Find(TCHAR_TO_UTF8(*Id));
                Detail+=Ingredient->Name+FString::Printf(TEXT(" (%d)   "),Items.Count(Ingredient->Key));
            }
            if (!Option.Purchase.IsEmpty())
            {
                const auto* Extra=FDataTable::Get().FindItem(FName(*Option.Purchase));
                Fee+=Extra->Price;
                Detail+=Extra->Name+TEXT("  现场购买");
            }
            Effect=Jobs.Effects(Option);
            Verb=Brew?TEXT("制药"):TEXT("烹饪");
        }
        else if (Farm)
        {
            Detail=FString::Printf(TEXT("生长 %d / %d 天    收获 %d 份"),Plot.Growth,Option.Days,
                Option.Quantity+int32(S.Assets.count("r3.read.C14.2")));
            const bool Ripe=Growing && Plot.Growth>=Option.Days;
            Effect=Ripe?TEXT("已成熟"):!Growing?TEXT("播种时浇水，雨天自动浇水"):
                (Plot.Watered || P->Raining())?TEXT("今天已浇水"):FString::Printf(TEXT("缺水 %d 天   连续 %d 天枯萎"),Plot.Dry,G.WiltDays);
            Verb=Ripe?TEXT("收获"):Growing?TEXT("浇水"):TEXT("播种");
        }
        else if (Tab==2)
        {
            Detail=TEXT("可钓到    ");
            for (int32 Id:Option.CatchIds) Detail+=Items.Find(FHomeSystem::Exhibit(Id)->Key)->Name+TEXT("   ");
            Effect=Jobs.Effects(Option)+FString::Printf(TEXT("     江鱼图鉴   %d / %d"),Jobs.FishCount(),G.Fish);
            Verb=TEXT("买饵垂钓");
            Label(FString::Printf(TEXT("成功率 %d%%  ·  空竿也消耗鱼饵和时间"),Jobs.PierStatus().Chance),L,Y+295,19,Gold,405);
            Label(TEXT("东翼钓场    车与宠物 → 步行至南桥头"),L,Y+348,18,Dim,405);
        }
        else if (Tab==3)
        {
            Detail=TEXT("采集一份药材，雨天步道关闭");
            Effect=TEXT("持采集证上山，制药无需出发");
            Verb=TEXT("上山采集");
        }
        else
        {
            const auto* Tool=Items.Find(TCHAR_TO_UTF8(*Option.Tool));
            Detail=FString::Printf(TEXT("%s  ·  %s     手艺 %d"),*Tool->Name,Items.Count(Tool->Key)?TEXT("已携带"):TEXT("未携带"),S.Economy.Skill);
            Effect=FString::Printf(TEXT("工钱 %d 元    占用今日结算"),Jobs.Income(Option));
            Verb=TEXT("接单并结算");
        }
        Label(Detail,R,Y+178,20,Paper,418);
        Label(Effect,R,Y+220,20,Mint,418);
        Label(FString::Printf(TEXT("%d 分钟     体力 −%d     花费 %d 元"),(Brew?G.BrewHalfHours:G.HalfHours)*30,G.Stamina,Fee),
              R,Y+272,19,Dim,418);
        Label(P->ActivityNote,R,Y+325,19,Gold,418);
        if (!Here) Verb=AtHome && Tab<=1?TEXT("住宅操作"):FString(TEXT("前往"))+Stops[P->ActivityStop()].Title;
        Button(R,Y+369,418,58,Verb,A::Produce,0,true);
        Button(24,Bottom+59,193,50,TEXT("Tab  我的背包"),A::Bag);
        Label(TEXT("数字键切换玩法    方向键选择    回车执行    G 或右键返回街区"),242,Bottom+84,18,Dim,W-270);
    }
    else if (Drawn==Pnl::Travel)
    {
        const auto& Assets=P->Life->Assets;
        const auto Car=Assets.Car();
        const auto Pet=Assets.Pet();
        const int Tab=P->TravelTab, Pick=P->TravelPick;
        const bool Cars=Tab==0,Care=Tab==2 && Pet.Row;
        const float X=W-588,Y=(Bottom-492+72)*.5f,L=X+20;
        const bool Open=!P->bRoad && Focus==Bazaar && !Late;
        Card(X,Y,564,492,Tile);
        if (!P->bConfirmDeal)
        {
            Button(L,Y+16,139,44,TEXT("1  轮渡车行"),A::Travel,0,Cars);
            Button(L+147,Y+16,152,44,TEXT("2  尾巴宠物店"),A::Travel,1,Tab==1);
            Button(L+307,Y+16,119,44,TEXT("3  照料"),A::Travel,2,Care,Pet.Row && !P->bDriving);
            Button(L+434,Y+16,90,44,TEXT("返回"),A::Close);
        }
        if (Care)
        {
            Label(Pet.Row->Name,L,Y+100,27,Paper,290);
            Label(Pet.Following?TEXT("已开启跟随"):TEXT("在家休息"),L+524,Y+100,19,Mint,215,1);
            const int Values[]={Pet.Trust,Pet.Food,Pet.Mood};
            const TCHAR* VNames[]={TEXT("亲密度"),TEXT("饱食度"),TEXT("心情")};
            for (int I=0;I<3;++I)
            {
                const float Top=Y+151+42*I;
                Label(VNames[I],L,Top,18,Dim);
                Rect(L+92,Top-4,356,8,Raised);
                Rect(L+92,Top-4,3.56f*Values[I],8,Values[I]<20?Gold:Mint);
                Label(FString::FromInt(Values[I]),L+516,Top,20,Paper,58,1);
            }
            Label(Pet.Fed?TEXT("今天已喂过"):FString::Printf(TEXT("今天还没喂    ·    此前连续 %d 天未喂"),Pet.Missed),L,Y+284,18,Pet.Fed?Mint:Gold);
            Label(FString::Printf(TEXT("连续 %d 天未喂会消沉，%d 天会走失。进屋或乘车时在外等候。"),Config.PetNeglectDays,Config.PetLostDays),L,Y+317,16,Dim,522);
            Button(L,Y+355,256,52,FString::Printf(TEXT("摸摸   %d / %d"),Pet.Pats,Config.PetPats),A::PetCare,0,false,Pet.Pats<Config.PetPats && Pet.Trust<100);
            Button(L+268,Y+355,256,52,FString::Printf(TEXT("喂食   %d 元"),Pet.FeedPrice()),A::PetCare,1,true,Pet.Food<100);
            Button(L,Y+419,256,52,TEXT("一起玩   半小时"),A::PetCare,2,false,!Pet.Played && !Late);
            Button(L+268,Y+419,256,52,Pet.Following?TEXT("回家休息"):TEXT("带出门"),A::PetCare,3);
        }
        else
        {
            const auto* Model=Cars?Assets.Model(Pick):nullptr;
            const auto* Breed=Cars?nullptr:Assets.Breed(Pick);
            const int Owned=Cars?Car.Id:Pet.Id;
            const bool Mine=Owned==Pick;
            const FString Title=Cars?Model->Name:Breed->Name;
            const int Price=Cars?Model->Price:Breed->Price;
            const int Amount=Mine?Price/2-(Cars?Car.Fees:0):-Price;
            const FString Verb=Mine?(Cars?TEXT("出售"):TEXT("送养")):TEXT("购买");
            if (P->bConfirmDeal)
            {
                Label(Verb+TEXT("  /  ")+Title,L,Y+68,27,Paper,518);
                Label(FString::Printf(TEXT("本次收支    %+d 元"),Amount),L,Y+153,25,Gold);
                Label(FString::Printf(TEXT("预计余额    %d 元"),S.Economy.Cash+Amount),L,Y+203,20,Paper);
                Label(Mine?(Cars?TEXT("原价一半回收，先扣欠费。车钥匙将一起收回。"):TEXT("方嫂将接手照料，返还原价一半。亲密度不保留。")):
                      (Cars?TEXT("车辆停在北桥头，停车期间照常收取维护费。"):TEXT("记得每天喂食。口粮在喂食时付款。")),L,Y+283,18,Dim,518);
                Button(L,Y+394,255,62,TEXT("取消"),A::Close);
                Button(L+268,Y+394,256,62,TEXT("确认")+Verb,A::ConfirmDeal,0,true);
            }
            else
            {
                for (int I=0;I<(Cars?9:12);++I)
                {
                    FString Name=Cars?Assets.Model(I+1)->Name:Assets.Breed(I+1)->Name;
                    if (Owned==I+1) Name+=TEXT(" · 我的");
                    else if (!Cars && Assets.Met(I+1)) Name+=TEXT(" · 见过");
                    Button(L+177*(I%3),Y+82+53*(I/3),170,46,Name,A::Inspect,I+1,Pick==I+1);
                }
                if (Cars)
                {
                    const FString Trait=Pick==4?TEXT("按时维护，心情每天 +2"):Pick==9?TEXT("按时维护，心情每天 +5"):
                        Pick==6?TEXT("购入时北岸声望 +1"):Pick==7?TEXT("购入时北岸声望 +2"):
                        Model->CargoBonus?FString::Printf(TEXT("超过 %d 箱，每多一箱加 %d 元"),Config.BaseCargo,Config.ExtraBoxPay):TEXT("北桥头取车，南桥头可交货");
                    Label(Trait,L,Y+230,16,Dim,354);
                }
                if (Cars && Car.Row)
                {
                    Label(FString::Printf(TEXT("%s    距北桥头 %.1f 米    欠 %d 元"),*Car.Row->Name,Car.Distance*.01,Car.Fees),L,Y+264,17,Mint,370);
                    if (Car.Fees) Button(L+380,Y+242,144,44,TEXT("补齐欠费"),A::PayCar);
                    else if (!Car.Ready(S.Meta.Day)) Label(TEXT("维修中"),L+522,Y+264,18,Gold,140,1);
                }
                Label(Title+FString::Printf(TEXT("    /    %d 元"),Price),L,Y+321,23,Paper,520);
                Label(Cars?FString::Printf(TEXT("速度 +%.0f%%    载货 %d 箱    维护 %d 元 / 天"),100*Model->SpeedBonus,Model->CargoBonus+Config.BaseCargo,Model->MaintPerDay):
                      FString::Printf(TEXT("口粮 %d 元 / 份    品种心情 +%d    %s"),Breed->FoodPerDay+(Pick==8?Config.OrangeExtra:0),Breed->MoodBonus,*Breed->Special),L,Y+360,18,Mint,520);
                const bool Later=!Cars && (Pick==7 || Pick==12);
                Label(Owned && !Mine?TEXT("同时限一只宠物和一辆车，请先选中已有的办理转让。"):
                      S.Meta.Day<23 && !Mine?(Later?TEXT("建议第 23 天后再买，该特殊效果暂未开放。"):TEXT("前期资金紧张，建议第 23 天后再买。请预留生活费。")):
                      Later?TEXT("仓储损耗、约会相关特性待对应玩法开放。"):
                      Open?TEXT("交易需再次确认"):TEXT("在集市办理交易，23 点打烊"),L,Y+397,17,Gold,520);
                if (!P->bRoad && Focus!=Bazaar) Button(L,Y+427,524,48,TEXT("前往集市"),A::Go,Bazaar,true);
                else Button(L,Y+427,524,48,Verb+TEXT("  ")+Title,A::Deal,0,true,Open && (!Owned || Mine));
            }
        }
        if (!P->bConfirmDeal && !P->bRoad && !Interior)
        {
            Button(24,Bottom+60,177,48,TEXT("步行至北桥头"),A::Access,0);
            Button(211,Bottom+60,177,48,TEXT("步行至南桥头"),A::Access,1);
        }
        Label(P->NoticeTime>0?P->Notice:P->bRoad?TEXT("返回桥头后下车，回街区再办理交易。"):
              Interior?TEXT("出门后可前往桥头。"):TEXT("北桥头装货，南桥头交货。右键返回。"),414,Bottom+84,18,P->NoticeTime>0?Mint:Dim,W-446);
    }
    else if (Main)
    {
        const float Span=(W-36)/6;
        const int Closest=P->Nearby(false);
        const FString Talk=AtHome?TEXT("1   住宅管理"):Interior?(P->Room==Gym?TEXT("1   健身训练"):TEXT("1   阅览区读书")):Focus!=INDEX_NONE?FString::Printf(TEXT("1   %s  ·  互动"),Stops[Focus].Title):
            FString::Printf(TEXT("1   前往%s"),Stops[Closest].Title);
        Button(24,Bottom+58,Span-12,52,Talk,A::Talk,0,true);
        Button(24+Span,Bottom+58,Span-12,52,Interior?TEXT("2   返回街道"):TEXT("2   街区导览"),A::Places);
        Button(24+Span*2,Bottom+58,Span-12,52,Late?TEXT("3   已到 23 点"):TEXT("3   等半小时"),A::Wait,0,false,!Late);
        Button(24+Span*3,Bottom+58,Span-12,52,TEXT("4   消息与提示"),A::Journal);
        Button(24+Span*4,Bottom+58,Span-12,52,TEXT("5   存档与读档"),A::Slots);

        Button(24+Span*5,Bottom+58,Span-12,52,TEXT("Tab   我的背包"),A::Bag);

        // Draw the nearest sign first, then cull overlaps before registering hit areas.
        TArray<FBox2D> Signs;
        for (int J=-1;!Interior && J<int32(UE_ARRAY_COUNT(Stops));++J)
        {
            if ((J==-1 && Focus==INDEX_NONE) || (J>=0 && J==Focus)) continue;
            const int I=J==-1?Focus:J;
            const FVector At=Project(I==Focus?P->GetActorLocation()+FVector(0,0,280):Stops[I].Pos+FVector(0,0,195),true);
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
    else if (Drawn==Pnl::Decor || Drawn==Pnl::Outing)
    {
        const auto& Home=P->Life->Home;
        const int R=AtHome?UnitOf(P->Room):0;
        const float X=W-587,Y=(Bottom-490+72)/2,L=X+20;
        const int Tab=P->DecorTab,Id=P->PartId,Level=Home.Level(R);
        Card(X,Y,568,490,Tile);
        Rect(X,Y+17,4,28,Mint);
        Button(X+458,Y+11,90,42,TEXT("返回"),A::Close);
        if (!AtHome)
        {
            Label(TEXT("集市代办   /   留一份纪念"),L,Y+33,23,Paper);
            Button(X+301,Y+11,147,42,TEXT("P   旅人留影"),A::Portrait);
            Label(TEXT("照相馆布景   ·   免费拍摄，原片存入背包"),L,Y+81,17,Mint);
            for (int I=1;I<=6;++I)
            {
                const auto& Name=P->Life->Items.Find(Home.Exhibit(I)->Key)->Name;
                const auto It=S.Assets.find("quay.chapter.completed");
                const int Chapter=It==S.Assets.end()?0:It->second;
                const int Need=I<4?0:I==4?5:6;
                Button(L+179*((I-1)%3),Y+101+49*((I-1)/3),170,42,Name+(Need>Chapter?
                    FString::Printf(TEXT("  ·  第 %d 章"),Need):TEXT("  /  拍摄")),A::Photo,I,false,Need<=Chapter && !Late);
            }
            const auto* Ticket=JiangAn::FDataTable::Get().FindItem(TEXT("I23"));
            Label(FString::Printf(TEXT("影院   /   %d 元   ·   等到开场后观影 2 小时，留票根"),Ticket->Price),L,Y+231,18,Gold);
            for (int I=0;I<4;++I)
                for (int Hall=1;Hall<=2;++Hall)
                {
                    const int Hour=10+I*3;
                    const auto& Film=P->Life->Items.Find(Home.Exhibit(Home.Showing(Hour,Hall))->Key)->Name;
                    Button(L+269*(Hall-1),Y+255+55*I,259,47,FString::Printf(TEXT("%d:00   %d 厅   %s"),Hour,Hall,*Film),
                        A::Movie,Hour*10+Hall,false,2*Hour>=2*S.Meta.Hour+S.Progress.HalfHour && S.Economy.Cash>=Ticket->Price);
                }
        }
        else
        {
            Label(P->Life->Assets.House(R)->Name+TEXT("  /  ")+Home.Tier(Level).Level,L,Y+32,23,Paper,240);
            Label(FString::Printf(TEXT("自住心情  +%d / 日"),Home.DailyMood(R)),L+422,Y+33,17,Mint,176,1);
            const TCHAR* Tabs[]={TEXT("装修与风格"),TEXT("家具店与布置"),TEXT("收藏陈列")};
            for (int I=0;I<3;++I) Button(L+179*I,Y+66,170,46,Tabs[I],A::Decor,I,Tab==I);
            if (!Tab)
            {
                if (Level<3)
                {
                    for (int I=1;I<=3;++I)
                    {
                        const auto& T=Home.Tier(I);
                        const float Top=Y+130+66*(I-1);
                        const int Fee=T.CumCost-Home.Tier(Level).CumCost;
                        Button(L,Top,188,55,T.Level+(I<=Level?TEXT("  ·  已有"):FString::Printf(TEXT("  +%d 元"),Fee)),A::SelectPart,I,Id==I,I>Level);
                        Label(FString::Printf(TEXT("心情 +%d    %s"),T.Mood,*T.Unlock),L+208,Top+28,17,Id==I?Gold:Paper,315);
                    }
                    const int Cost=Home.Tier(Id).CumCost-Home.Tier(Level).CumCost;
                    Button(L,Y+337,528,54,Id?FString::Printf(TEXT("确认装修   ·   支付 %d 元"),Cost):TEXT("选择装修档位"),
                        A::ApplyPart,0,true,Id && S.Economy.Cash>=Cost);
                }
                else
                {
                    Label(TEXT("室内配色   /   随时切换，不影响加成"),L,Y+152,18,Dim);
                    const TCHAR* Styles[]={TEXT("江畔民居"),TEXT("老城洋房"),TEXT("简约"),TEXT("复古")};
                    const uint32 Tints[]={0xe3af76,0xbd5441,0xb8cbd5,0xad8847};
                    for (int I=0;I<4;++I)
                    {
                        const float A0=L+(I%2)*269,B0=Y+182+69*(I/2);
                        Button(A0,B0,259,55,Styles[I],A::Style,I,Home.Style(R)==I);
                        Rect(A0+15,B0+15,22,25,Hue(Tints[I]));
                    }
                    Label(Home.Invited()?TEXT("已约好陈伯明天来访，来访前请保留住处。"):
                        TEXT("入住后可在街上邀请交情达到 4 的陈伯次日来访。"),L,Y+350,18,Mint,523);
                }
                Button(L,Y+412,528,55,Level?FString::Printf(TEXT("本宅储物柜   ·   %d / %d 格"),P->Life->Items.LockerUsed(R),Home.LockerSize(S,R)):
                    TEXT("简装后开放本宅储物柜"),A::Locker,0,false,Level>0);
            }
            else
            {
                const auto List=P->Available();
                const int Page=P->DecorPage,Per=Tab==1?8:4,Pages=FMath::Max(1,(List.Num()+Per-1)/Per);
                Label(Tab==1?TEXT("购买后摆放到固定位置，收起可再摆"):
                    FString::Printf(TEXT("在架 %d / %d   ·   陈列心情 +%d"),Home.Shown(R),Home.Slots(R),Home.DisplayMood(R)),L,Y+142,16,Mint,291);
                Button(L+301,Y+123,75,37,TEXT("上页"),A::DecorPage,-1,false,Page>0);
                Label(FString::Printf(TEXT("%d / %d"),Page+1,Pages),L+414,Y+142,16,Paper,69,.5f);
                Button(L+453,Y+123,75,37,TEXT("下页"),A::DecorPage,1,false,Page+1<Pages);
                if (Tab==2)
                {
                    for (int I=1;I<=Home.Slots(R);++I)
                    {
                        const int Code=Home.At(R,I);
                        const auto Name=Code?P->Life->Items.Find(Home.Exhibit(Code)->Key)->Name:FString::Printf(TEXT("空位 %d"),I);
                        Button(L+89*((I-1)%6),Y+171+46*((I-1)/6),83,40,Name,A::SelectSlot,I,P->ShelfSlot==I);
                    }
                    if (!Home.Slots(R)) Label(TEXT("精装后购买并摆好收藏架，每座开放 6 位。"),L,Y+211,18,Gold);
                    if (!List.Num()) Label(TEXT("背包还没有藏品。可去书局买书或花。"),L,Y+312,18,Dim);
                }
                for (int I=0;I<Per && List.IsValidIndex(Page*Per+I);++I)
                {
                    const int N=List[Page*Per+I];
                    FString Name;
                    if (Tab==1)
                    {
                        const auto& F=*Home.Piece(N);
                        const int State=Home.Status(R,N);
                        Name=(N==21?FString(TEXT("第二座收藏架")):F.Name)+(State==2?TEXT("   /   已摆"):State?
                            TEXT("   /   已购"):FString::Printf(TEXT("   /   %d 元"),F.Price));
                    }
                    else
                    {
                        const auto& Key=Home.Exhibit(N)->Key;
                        Name=P->Life->Items.Find(Key)->Name+FString::Printf(TEXT("   × %d"),P->Life->Items.Count(Key));
                    }
                    Button(L+269*(I%2),Y+(Tab==1?171:269)+49*(I/2),259,43,Name,A::SelectPart,N,N==Id);
                }
                Rect(L,Y+374,528,1,Rule);
                if (Tab==1)
                {
                    const int State=Home.Status(R,Id);
                    const auto* F=Home.Piece(Id);
                    const bool Locked=!State && ((Id==16 && Level<2) || (Id==21 && !Home.Status(R,16)));
                    Label(F?F->Group+TEXT("  /  ")+F->Effect:TEXT("选择家具查看作用"),L,Y+397,18,Dim,524);
                    Button(L,Y+423,528,48,!F?TEXT("尚未选择"):Locked?(Id==16?TEXT("精装后可购买"):TEXT("需先购第一座")):State==2?
                        TEXT("收起家具"):State?TEXT("摆放到房间"):FString::Printf(TEXT("确认购买  ·  %d 元"),F->Price),
                        A::ApplyPart,0,true,F && !Locked && (State || S.Economy.Cash>=F->Price));
                }
                else
                {
                    const int Current=Home.At(R,P->ShelfSlot);
                    const auto* E=Home.Exhibit(Current?Current:Id);
                    Label(E?FString::Printf(TEXT("%s   /   %s   ·   心情 +%d    %s"),*E->Row->Name,*E->Row->Needs,E->Row->Mood,
                        Home.Awarded(Current?Current:Id)?TEXT("首摆已领"):TEXT("首摆可提升上限")):TEXT("上方选位置，下方选背包藏品"),L,Y+398,17,Dim,526);
                    Button(L,Y+423,257,48,TEXT("取回选中藏品"),A::TakeBack,0,false,Current!=0);
                    Button(L+269,Y+423,259,48,TEXT("摆到选中空位"),A::ApplyPart,0,true,Home.Slots(R)>0 && Id && !Current);
                }
            }
        }
        Label(P->NoticeTime>0?P->Notice:TEXT("右键或 Q 返回   ·   选择后再确认操作"),28,Bottom+86,19,P->NoticeTime>0?Mint:Dim,W-60);
    }
    else if (Drawn==Pnl::Housing)
    {
        const auto& Assets=P->Life->Assets;
        const auto& Rules=JiangAn::FDataTable::Get().Rules();
        const int32 Unit=P->HomeChoice;
        const auto C=Assets.Contract(Unit);
        const int32 Cash=S.Economy.Cash;
        const float X=AtHome?W-555:(W-948)/2,Y=(Bottom-482+72)/2;
        const float Width=AtHome?534:948;
        const float L=X+(AtHome?24:304), Span=Width-24-(L-X);
        const float Half=(Span-12)/2;
        const bool HasLease=Assets.LeaseActive();
        const auto Pending=P->HomePending;
        if (!AtHome) Rect(0,72,W,Bottom-72,Hue(0x030607,.46f));
        Card(X,Y,Width,482,Tile);
        Rect(X,Y+19,4,31,Mint);
        Label(AtHome?TEXT("我的住宅"):TEXT("吴姐  /  江湾旅社"),X+23,Y+35,25,Paper);
        Label(FString::Printf(TEXT("对岸声望    %d / %d"),S.Progress.Reputation[1],Rules.ReputationCap),
              X+Width-142,Y+35,17,Mint,180,1);
        Button(X+Width-115,Y+13,93,44,TEXT("返回"),A::Close);
        Rect(X+22,Y+68,Width-44,1,Rule);
        if (!AtHome)
        {
            Button(X+22,Y+87,250,64,TEXT("1    长租与储物"),A::Unit,0,!Unit);
            for (int I=27;I<=29;++I)
            {
                const auto CardInfo=Assets.Contract(I);
                const auto Status=CardInfo.Occupied?TEXT("自住"):CardInfo.Let?TEXT("出租中"):CardInfo.Bought?TEXT("空置"):TEXT("在售");
                Button(X+22,Y+87+(I-26)*79,250,64,FString::Printf(TEXT("%d    %s    ·    %s"),I-25,
                    *CardInfo.Row->Name,Status),A::Unit,I,I==Unit);
            }
            Button(X+22,Y+406,250,54,TEXT("前往码头接对岸委托"),A::Go,Dock);
        }
        if (Pending!=A::None)
        {
            int32 Cost=0;
            FString Description,Note;
            if (Pending==A::Lease)
            {
                Cost=Rules.MonthlyRent+Rules.Utilities;
                Description=TEXT("签订江湾旅社长租合同");
                Note=FString::Printf(TEXT("租金 %d 元，水电 %d 元，共 %d 天。"),Rules.MonthlyRent,Rules.Utilities,Rules.RentDays);
            }
            else if (Pending==A::MoveIn)
            {
                Description=C.Occupied?TEXT("搬离当前自住房？"):TEXT("确认变更当前住处？");
                Note=TEXT("原自住房变为空置。当天短休次数不重置。");
            }
            else if (Pending==A::Let)
            {
                Description=C.Let?TEXT("收回这套住宅？"):TEXT("开始出租这套住宅？");
                Note=C.Let?TEXT("停止收租，未满一元的余额保留。"):
                    FString::Printf(TEXT("月租 %d 元，次日开始按天入账。出租时不可进入。"),C.Row->Rent);
            }
            else if (Pending==A::PayDue)
            {
                Description=TEXT("补交一期到期月供？");
                Cost=C.Row->Monthly;
                Note=TEXT("按原合同扣款，不收罚息。");
            }
            else if (C.Row)
            {
                const bool Full=Pending==A::Outright;
                Cost=Full?C.Row->Full:C.Row->Downpay;
                Description=C.Row->Name+(Full?TEXT("  ·  全款购入"):TEXT("  ·  签订分期合同"));
                Note=Full?TEXT("支付后结清，无后续月供。"):FString::Printf(TEXT("第 %d 天起每 %d 天扣 %d 元，共 %d 期。"),
                    S.Meta.Day+Rules.RentDays,Rules.RentDays,C.Row->Monthly,C.Row->Months);
            }
            Label(Description,L,Y+130,24,Gold,Span);
            Label(Note,L,Y+196,18,Paper,Span);
            Label(FString::Printf(TEXT("本次支付 %d 元     ·     余额 %d 元"),Cost,Cash-Cost),L,Y+270,22,Mint,Span);
            Button(L,Y+363,Half,60,TEXT("取消"),A::Close);
            Button(L+Half+12,Y+363,Half,60,TEXT("确认办理"),A::HomeConfirm,0,true);
        }
        else if (!Unit)
        {
            const int32 Total=Rules.MonthlyRent+Rules.Utilities;
            const bool Here=Assets.Current()==0;
            Label(TEXT("山顶长租   /   江湾旅社"),L,Y+110,25,Paper);
            Label(FString::Printf(TEXT("%d 天   ·   租金 %d 元   +   水电 %d 元"),Rules.RentDays,Rules.MonthlyRent,Rules.Utilities),L,Y+157,19,Mint);
            Label(HasLease?FString::Printf(TEXT("有效至第 %d 天（含当天）  ·  %s"),S.Progress.RentUntil,Here?TEXT("当前住处"):TEXT("可搬回")):
                Assets.Current()>0?TEXT("已入住自住房"):FString::Printf(TEXT("签约需 %d 元  ·  还差 %d 元"),Total,FMath::Max(0,Total-Cash)),L,Y+202,18,Dim,Span);
            Label(TEXT("短休 1 小时   ·   体力 +20   饱腹 +10   每天限一次"),L,Y+251,17,Paper);
            Button(L,Y+288,Half,54,HasLease?(Here?TEXT("长租生效中"):TEXT("搬回旅社")):TEXT("办理长租"),
                HasLease?A::MoveIn:A::Lease,0,true,HasLease?!Here:Assets.Current()<0 && Cash>=Total);
            Button(L+Half+12,Y+288,Half,54,TEXT("回房短休"),A::Rest,0,false,Assets.CanRest(0));
            Button(L,Y+359,Span,55,FString::Printf(TEXT("打开储物柜     %d / 30 格"),P->Life->Items.LockerUsed()),A::Locker,0,false,HasLease || P->Life->Items.LockerUsed()>0);
            Label(TEXT("租期内可存取，退租后仍可在前台取回物品。"),L,Y+446,16,Dim);
        }
        else if (C.Row)
        {
            const auto& Row=*C.Row;
            Label(Row.Name,L,Y+109,25,Paper);
            Label(FString::Printf(TEXT("月租  %d 元"),Row.Rent),L+Span,Y+109,18,Mint,162,1);
            if (!C.Bought)
            {
                const bool Qualified=S.Progress.Reputation[1]>=Assets.RequiredRep;
                Label(Unit==27?TEXT("朝东  ·  单层民居"):Unit==28?TEXT("带院落  ·  半山台地"):TEXT("两层  ·  临江露台"),L,Y+156,18,Dim);
                Label(FString::Printf(TEXT("首付 %d 元    +    月供 %d 元 × %d 期"),Row.Downpay,Row.Monthly,Row.Months),L,Y+214,22,Paper,Span);
                Label(FString::Printf(TEXT("分期合计 %d 元    /    全款 %d 元"),Row.Downpay+Row.Monthly*Row.Months,Row.Full),L,Y+254,18,Mint);
                Label(FString::Printf(TEXT("需对岸声望 %d    ·    首付还差 %d 元"),Assets.RequiredRep,FMath::Max(0,Row.Downpay-Cash)),
                      L,Y+312,18,Qualified && Cash>=Row.Downpay?Mint:Gold);
                Button(L,Y+365,Half,58,TEXT("支付首付"),A::Downpayment,0,true,Qualified && Cash>=Row.Downpay);
                Button(L+Half+12,Y+365,Half,58,TEXT("全款购房"),A::Outright,0,false,Qualified && Cash>=Row.Full);
            }
            else
            {
                Label(C.Full?TEXT("全款  ·  房款已结清"):FString::Printf(TEXT("第 %d 天购入   ·   月供 %d 元   ·   已还 %d / %d 期"),
                    C.Bought,Row.Monthly,C.Paid,Row.Months),L,Y+152,18,Paper,Span);
                Label(C.Due?FString::Printf(TEXT("欠 %d 期  ·  换日重试，不收罚息"),C.Due):
                    C.Next?FString::Printf(TEXT("下期扣款    第 %d 天"),C.Next):TEXT("无待还月供"),L,Y+193,18,C.Due?Gold:Mint,Span);
                if (AtHome)
                {
                    Button(L,Y+234,Span,53,C.Occupied?TEXT("1    在家过夜并保存"):TEXT("设为当前住处"),C.Occupied?A::Do:A::MoveIn,0,true);
                    Button(L,Y+298,Half,51,TEXT("短休 1 小时"),A::Rest,0,false,Assets.CanRest(Unit));
                    if (Unit==29) Button(L+Half+12,Y+298,Half,51,P->Room==Terrace?TEXT("回到一楼"):TEXT("上二楼露台"),A::Stairs);
                    Button(L,Y+360,Half,50,TEXT("2    装修与布置"),A::Decor);
                    Button(L+Half+12,Y+360,Half,50,TEXT("返回旅社门前"),A::LeaveRoom);
                    Label(C.Occupied?P->NightInfo:TEXT("入住后可在家过夜和短休。"),L,Y+446,16,Dim,Span);
                }
                else
                {
                    Button(L,Y+242,Half,53,TEXT("进入住宅"),A::Visit,0,true,!C.Let);
                    Button(L+Half+12,Y+242,Half,53,C.Occupied?TEXT("搬离自宅"):TEXT("搬入自住"),A::MoveIn,0,false,!C.Let);
                    Button(L,Y+311,Half,53,C.Let?TEXT("收回住宅"):TEXT("出租住宅"),A::Let,0,false,!C.Occupied);
                    Button(L+Half+12,Y+311,Half,53,TEXT("补交一期"),A::PayDue,0,false,C.Due>0 && Cash>=Row.Monthly);
                    Label(C.Occupied?TEXT("搬离后可出租。短休和在家过夜请进入住宅。"):TEXT("出租按天结算，收回后可再次入住。"),L,Y+420,17,Dim,Span);
                }
            }
        }
        Label(P->NoticeTime>0?P->Notice:TEXT("右键或 Q 返回    ·    购房和变更合同需确认"),28,Bottom+86,19,P->NoticeTime>0?Mint:Dim,W-60);
    }
    else if (P->Browsing())
    {
        using namespace JiangAn;
        const bool Shop=Drawn==Pnl::Shop, Bag=Drawn==Pnl::Bag;
        const int Cabinet=AtHome?UnitOf(P->Room):0;
        const bool Fair=Shop && Focus==Bazaar, Locker=Drawn==Pnl::Locker;
        const auto& Items=P->Life->Items;
        const float X=(W-1160)/2,Y=(Bottom-488+72)/2;
        const int32 Page=P->Cursor/12, Pages=FMath::Max(1,(P->Listings.Num()+11)/12);
        const TCHAR* Types[]={TEXT("全部"),TEXT("即用"),TEXT("携带"),TEXT("装备"),TEXT("凭证"),TEXT("材料")};
        const TCHAR* Shops[]={TEXT("山茶衣舍"),TEXT("轮渡车行"),TEXT("商场服务"),TEXT("材料铺"),TEXT("洗浴前台"),TEXT("咖啡店"),TEXT("餐厅")};
        const auto Header=Locker?(P->bWithdraw?TEXT("储物柜取出"):TEXT("背包存入")):Shop?(Focus==Park?TEXT("江边办证点"):Stops[Focus].Title):Bag?TEXT("我的背包"):TEXT("商品图鉴");
        Rect(0,72,W,Bottom-72,Hue(0x01080b,.44f));
        Card(X,Y,1160,488,Tile);
        Rect(X,Y+17,5,30,Mint);
        Label(Header,X+22,Y+32,26,Paper,164);
        const bool Full=Items.Used()>=Items.Capacity();
        Label(FString::Printf(TEXT("背包   %d / %d 格"),Items.Used(),Items.Capacity()),X+198,Y+32,20,Full?Gold:Mint);
        if (Locker)
            Label(FString::Printf(TEXT("%s柜   %d / %d 格"),AtHome?TEXT("本宅"):TEXT("旅社"),Items.LockerUsed(Cabinet),AtHome?P->Life->Home.LockerSize(S,Cabinet):Items.LockerCapacity),X+370,Y+32,17,Dim,213);
        else if (Shop && Focus==Books)
        {
            const auto It=S.Assets.find("r3.books");
            Label(Items.HasPermit("V06")?TEXT("已获借阅证"):FString::Printf(TEXT("书局消费   %d / 50 元"),It==S.Assets.end()?0:It->second),
                X+374,Y+32,16,Dim,194);
        }
        else Label(Shop?TEXT("选择商品后在下方购买"):Bag?TEXT("每格最多 9 件"):TEXT("100 种  ·  书名、花种分列"),X+370,Y+32,16,Dim,208);
        Button(X+596,Y+12,96,40,TEXT("上一页"),A::Page,-1,false,Page>0);
        Label(FString::Printf(TEXT("%d / %d"),Page+1,Pages),X+742,Y+32,17,Paper,80,.5f);
        Button(X+792,Y+12,96,40,TEXT("下一页"),A::Page,1,false,Page+1<Pages);
        if (Locker)
            Button(X+906,Y+12,124,40,P->bWithdraw?TEXT("切到存入"):TEXT("切到取出"),A::Locker,P->bWithdraw?0:1,false,AtHome || !P->bWithdraw || P->Life->Assets.LeaseActive());
        else Button(X+906,Y+12,124,40,Bag?TEXT("商品图鉴"):TEXT("我的背包"),Bag?A::Catalog:A::Bag);
        Button(X+1042,Y+12,98,40,TEXT("返回"),A::Close);
        Rect(X+20,Y+62,1120,1,Rule);
        for (int32 I=0;I<(Fair?7:6);++I)
            Button(X+20,Y+74+I*39,148,35,Fair?Shops[I]:Types[I],A::Category,I,I==P->Category);
        for (int32 I=0;I<12;++I)
        {
            const int32 At=Page*12+I;
            const float L=X+184+(I%4)*241,T=Y+74+(I/4)*91;
            if (!P->Listings.IsValidIndex(At)) { Card(L,T,232,82,Ink); continue; }
            const auto& Entry=P->Listings[At];
            const auto& Product=*Entry.Product;
            const auto& Key=Product.Key;
            const bool Worn=Items.Equipped(Key), Picked=At==P->Cursor;
            const int32 Cost=Items.Price(Product);
            const FBox2D Bounds(FVector2D(L*K,T*K),FVector2D((L+232)*K,(T+82)*K));
            const bool Hot=Bounds.IsInsideOrOn(Mouse);
            Card(L,T,232,82,Picked?Hue(0x2e443f):Hot?Hover:Raised);
            Buttons.Add({Bounds,A::Pick,At});
            if (Picked) Rect(L,T+5,4,72,Gold);
            const auto Color=Picked?Gold:Paper;
            Label(Product.Name,L+13,T+23,19,Color,130);
            if (Bag || Locker)
                Label(Worn?TEXT("已装备"):FString::Printf(TEXT("× %d"),Entry.Quantity),L+218,T+23,17,Mint,75,1);
            else
                Label(FString::Printf(TEXT("%d 元"),Cost),L+218,T+23,17,Shop && Cost>S.Economy.Cash?Hue(0xff8574):Mint,72,1);
            Label(Product.Detail,L+13,T+57,16,Dim,207);
        }
        if (P->Listings.IsEmpty())
            Label(Locker?TEXT("这栏还没有可转移的物品"):Bag?(P->Category==1?TEXT("即用商品当场生效，不占背包格。"):TEXT("这里还没有物品。打开商品图鉴看看吧。")):TEXT("这个分类暂无商品"),
                X+660,Y+205,20,Dim,680,.5f);
        Rect(X+20,Y+353,1120,1,Rule);
        if (P->Listings.IsValidIndex(P->Cursor))
        {
            const auto& Product=*P->Listings[P->Cursor].Product;
            const auto& R=*Product.Row;
            const auto& Key=Product.Key;
            const auto Qty=Items.Count(Key);
            const int32 Cost=Items.Price(Product);
            const auto Type=R.KindName;
            Label(FString::Printf(TEXT("%s   /   %s     ·     持有 %d"),*Product.Name,*Type,Qty),X+24,Y+380,21,Paper,590);
            Label(Product.Detail,X+24,Y+415,18,Mint,606);
            FString Hint;
            if (Locker)
            {
                Hint=FString::Printf(TEXT("背包 %d 件    ·    柜中 %d 件"),Qty,Items.Stored(Key,Cabinet));
                Button(X+891,Y+370,247,51,P->bWithdraw?TEXT("取回一件"):TEXT("存入一件"),A::Transfer,0,true);
            }
            else if (Shop)
            {
                const auto Offer=Items.CanBuy(Key,P->Counter());
                Hint=Offer.Ok?FString::Printf(TEXT("购买后还剩 %d 元    ·    %s"),S.Economy.Cash-Cost,
                    Product.HalfHours==1?TEXT("耗时半小时"):Product.HalfHours==2?TEXT("耗时一小时"):TEXT("不耗时")):Offer.Message;
                const bool Later=Product.Kind==EItemKind::Material || Key=="V07" || Key=="V08" ||
                    (Product.Kind==EItemKind::Carry && Key!="C01" && Key!="C06" && Key!="C07" && Key!="C08" && Key!="C09" &&
                        R.UseWhen!=TEXT("任何人") && R.Id!=FName(TEXT("C14"))) ||
                    Key=="E02" || Key=="E03" || Key=="E04" || Key=="E05" || Key=="E07" || Key=="E14" || Key=="E15";
                if (Offer.Ok && Later) Hint+=TEXT("   ·   对应活动未开放，可先备货");
                Button(X+891,Y+370,247,51,Offer.Ok?FString::Printf(TEXT("%s    %d 元"),Product.HalfHours?TEXT("当场消费"):TEXT("买一件"),Cost):Offer.Message,
                    A::Transact,0,true,Offer.Ok);
                if (P->Counter()==ECounter::Market)
                    Button(X+640,Y+370,238,51,Items.Expanded()?TEXT("背包已扩容"):FString::Printf(TEXT("扩到 12 格  ·  %d 元"),Items.ExpansionPrice()),
                        A::Expand,0,false,!Items.Expanded() && S.Economy.Cash>=Items.ExpansionPrice() && !Late);
            }
            else if (Bag)
            {
                const bool Wear=Product.Kind==EItemKind::Gear;
                const bool Gift=R.UseWhen==TEXT("任何人");
                const bool Book=R.Id==FName(TEXT("C14"));
                const bool Direct=R.KindName==TEXT("成品") || Key=="C01" || Key=="C06" || Key=="C07" || Key=="C08" || Key=="C09";
                const auto Verb=Wear?(Items.Equipped(Key)?TEXT("卸下"):TEXT("装备")):Book?TEXT("读完这本书"):
                    Gift?TEXT("送给陈伯"):R.KindName==TEXT("藏品")?TEXT("在家陈列"):Product.Kind==EItemKind::Material?TEXT("这是材料"):
                    Product.Kind==EItemKind::Permit?TEXT("自动核验"):Direct?TEXT("使用一件"):TEXT("情境使用");
                const bool Ready=Wear || Book || Direct || (Gift && Focus==Chen && !Late);
                Button(X+891,Y+370,247,51,Verb,A::Transact,0,true,Ready && !P->bConfirmDrop);
                if (Product.InBag())
                    Button(X+665,Y+370,211,51,P->bConfirmDrop?TEXT("确认丢弃一件"):TEXT("丢弃一件"),A::Drop,0,P->bConfirmDrop);
                Hint=P->bConfirmDrop?TEXT("丢弃后无法找回，右键取消"):Book?TEXT("阅读一小时，消耗该本。上限成长与书局训练共用周额度。"):
                    Gift?TEXT("白天在陈伯身边可以送礼"):Wear?TEXT("同栏替换，卸下后保留装备"):R.KindName==TEXT("藏品")?TEXT("进入住宅，在布置页选择陈列"):Product.Kind==EItemKind::Material?
                    TEXT("需要加工，不可直接使用"):Direct?TEXT("条件不足时不消耗"):TEXT("在对应活动中生效，未开放的活动暂不可用");
            }
            else
            {
                const auto Where=Product.Counter==ECounter::Noodles?TEXT("兰姨面馆"):Product.Counter==ECounter::Books?TEXT("索道书局"):
                    Product.Counter==ECounter::River?TEXT("滨江公园"):Product.Counter==ECounter::None?TEXT("仅供查阅，当前街区不出售"):TEXT("江畔集市");
                Hint=R.Id.ToString()+TEXT("     /     ")+Where;
            }
            Label(Hint,X+24,Y+455,16,Gold,605);
        }
        if (Full && !Locker)
        {
            if (Bag && Focus==Inn && !Interior && P->Life->Assets.LeaseActive())
                Button(X+830,Y+429,308,46,TEXT("背包已满  ·  打开储物柜"),A::Housing,0,true);
            else Label(TEXT("背包已满  ·  旅社长租后可储物"),X+1140,Y+457,16,Gold,455,1);
        }
        Label(P->NoticeTime>0?P->Notice:TEXT("单击选中    ·    方向键移动    ·    滚轮翻页    ·    右键返回"),28,Bottom+87,19,P->NoticeTime>0?Mint:Dim,W-60);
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
            const TCHAR* Kind[]={TEXT("接班"),TEXT("闲聊"),TEXT("吃面"),TEXT("游园与晨练"),TEXT("住宿与房产"),TEXT("健身"),TEXT("读书与选购"),TEXT("装备与补给")};
            static_assert(UE_ARRAY_COUNT(Kind)==UE_ARRAY_COUNT(Stops));
            for (int I=0;I<UE_ARRAY_COUNT(Stops);++I)
            {
                const auto D=FVector::Dist2D(P->GetActorLocation(),Stops[I].Pos);
                const FString Distance=Focus==I?TEXT("已到达"):FString::Printf(TEXT("%.1f 米"),D/100);
                Button(L,199+I*46,472,41,FString::Printf(TEXT("%d    %s     /     %s      ·      %s"),I+1,Stops[I].Title,Kind[I],*Distance),A::Go,I);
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
            const bool Next=P->Pending==A::SecondRun;
            const bool Save=P->Pending==A::Save || Next, Quit=P->Pending==A::Quit;
            const bool Existing=P->Saves[P->Selected].Exists;
            Label(Next?FString::Printf(TEXT("在槽位 0%d 开始二周目？"),P->Selected+1):Quit?TEXT("退出游戏？"):FString::Printf(TEXT("%s旅程 0%d？"),
                Save?(Existing?TEXT("覆盖"):TEXT("保存到")):TEXT("读取"),P->Selected+1),L,214,25,Paper);
            Label(Quit?TEXT("退出前请确保已保存。"):P->Saves[P->Selected].Summary,L,269,20,Mint,460);
            Label(FString::Printf(TEXT("当前    第 %d 天  %02d:%02d     %d 元"),S.Meta.Day,S.Meta.Hour,S.Progress.HalfHour*30,S.Economy.Cash),L,316,18,Dim);
            Label(Next?(Existing?TEXT("将覆盖目标槽位，当前槽位不变。"):TEXT("当前槽位不变。未保存的进度请先保存。")):Save?(Existing?TEXT("此位置的旧进度将被替换。"):TEXT("将创建一个新存档。")):TEXT("尚未保存的进度将丢失。"),L,378,18,Paper);
            Button(L,456,226,54,TEXT("取消"),A::Close);
            Button(L+238,456,234,54,Next?TEXT("确认开启"):Quit?TEXT("确认退出"):Save?TEXT("确认保存"):TEXT("确认读取"),A::Confirm,0,true);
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
            const TCHAR* MainChoice[]={TEXT("接下这班活"),TEXT("和陈伯闲聊"),TEXT("点一碗面"),TEXT("沿江散步"),TEXT("确认过夜并保存"),
                Interior?TEXT("开始健身"):TEXT("进入健身房"),Interior?TEXT("开始阅读"):TEXT("进入书局二楼"),TEXT("逛逛各家摊位")};
            static_assert(UE_ARRAY_COUNT(MainChoice)==UE_ARRAY_COUNT(Stops));
            FString Details;
            bool Enabled=!Late || Focus==Inn;
            if (Focus==Bazaar) Details=TEXT("衣舍 / 车行 / 商场 / 材料 / 洗浴 / 咖啡 / 餐厅");
            if (Focus==Dock)
            {
                Details=TEXT("工资当天到账，每天只结算一班。");
                if (P->Life->Items.CarryCost(16)!=16 && P->Prompt(Focus).StartsWith(TEXT("搬货")))
                    Details=FString::Printf(TEXT("装备生效  ·  本次搬货消耗 %d 体力"),P->Life->Items.CarryCost(16));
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
            if (Focus==Inn) Details=P->NightInfo;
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
            {
                Button(L,402,230,50,TEXT("3    晨练   ·   体力 -4"),A::Train,0,false,P->TrainingGain>0);
                Button(L+242,402,230,50,TEXT("去钓鱼"),A::Activities,2);
            }
            else if (Interior)
                Button(L,402,472,50,TEXT("3    返回街道"),A::LeaveRoom);
            else if (Focus==Dock && !Late)
            {
                const auto Offer=P->Life->Economy.DailyIncome(P->EastOrder());
                const bool Ready=Offer.IsSet() && S.Progress.SettledDay!=S.Meta.Day && 2*S.Meta.Hour+S.Progress.HalfHour<=38;
                const int Pay=Offer.IsSet()?Offer.GetValue().Commission:Config.DailyCommission;
                Button(L,402,231,50,FString::Printf(TEXT("3  对岸交货  4h / %d 元"),Pay),A::EastJob,0,false,Ready);
                Button(L+241,402,231,50,FString::Printf(TEXT("北岸交货  4h / %d 元"),Pay),A::EastJob,2,false,Ready);
            }
            else if (Focus!=Inn)
                Button(L,402,472,50,Late?TEXT("前往旅社"):TEXT("去别的地方"),Late?A::Go:A::Places,Inn);
            else Button(L,402,472,50,TEXT("3    吴姐  ·  长租、储物与房产"),A::Housing);
            if ((Focus==Noodles || Focus==Books || Focus==Park) && !Late)
                Button(L,481,472,50,Focus==Park?TEXT("4    办理钓鱼证"):Focus==Books?TEXT("4    选书、花与礼物"):TEXT("4    查看菜单与打包食品"),A::Shop);
            else if (Focus==Dock && !Late)
            {
                const auto Both=P->Life->Economy.DailyIncome(P->EastOrder(true));
                const bool Ready=Both.IsSet() && S.Progress.SettledDay!=S.Meta.Day && 2*S.Meta.Hour+S.Progress.HalfHour<=30;
                Button(L,481,472,50,Ready?FString::Printf(TEXT("4    对岸搬货与交货   ·   8 小时  /  共 %d 元"),
                    int32(Both.GetValue().Net())):TEXT("对岸联班  ·  今日不可接"),A::EastJob,1,false,Ready);
            }
            else if (Focus==Chen && !Late)
            {
                Button(L,481,230,50,FString::Printf(TEXT("宴请  ·  %d 元 / 半小时"),Config.HostMeal),A::Dine,0,false,S.Meta.Hour>=10 && S.Meta.Hour<22);
                Button(L+242,481,230,50,P->Life->Home.Invited()?TEXT("明日来访"):FString::Printf(TEXT("邀请来访  ·  交情 %d / 5"),P->Life->Home.Friendship()),A::Invite);
            }
            else if (Focus==Bazaar && !Late)
            {
                Button(L,481,230,50,TEXT("照相馆与电影院"),A::Outing);
                Button(L+242,481,230,50,TEXT("车行与宠物店"),A::Travel);
            }
            else if (Focus==Inn) Button(L,481,472,50,TEXT("另选存档位置"),A::Slots);
            else Button(L,481,472,50,Interior?TEXT("继续在室内走走"):TEXT("离开"),A::Close);
        }
        else
        {
            Label(TEXT("点地面行走，点地点牌自动前往。"),L,188,18,Mint);
            Label(TEXT("WASD 移动    滚轮缩放    方向键调整镜头"),L,225,17,Dim);
            Label(TEXT("E 互动    J 消息    F5 保存    F9 读档"),L,258,17,Dim);
            Button(L,301,230,52,TEXT("继续游戏"),A::Close,0,true);
            Button(L+242,301,230,52,TEXT("这一章"),A::Chapter);
            Button(L,366,230,52,TEXT("存档与读档"),A::Slots);
            Button(L+242,366,230,52,TEXT("P   旅人留影"),A::Portrait,0,false,!P->bRoad);
            Button(L,431,230,52,TEXT("消息与提示"),A::Journal);
            Button(L+242,431,230,52,TEXT("N   街坊"),A::People);
            Button(L,496,472,52,TEXT("退出游戏"),A::Quit);
        }
    }
    if (TestPhoto) TestStage(P);
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayPierTest"))) TestPier(P);
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayTravelTest"))) TestTravel(P);
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayStoryTest"))) TestStoryRoutes(P);
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayActivityTest"))) TestActivities(P);
    else if (FParse::Param(FCommandLine::Get(),TEXT("QuayDecorTest")) || FParse::Param(FCommandLine::Get(),TEXT("QuayR3Test"))) TestDecor(P);
    else if (FParse::Param(FCommandLine::Get(),TEXT("QuayHomesTest"))) TestHomes(P);
    else if (FParse::Param(FCommandLine::Get(),TEXT("QuayUITest"))) TestUI(P);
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
    auto QuietTraining=[&](const TCHAR* Prefix)
    {
        Check(Drawn==Pnl::Street && P->NoticeTime<=0 && !P->Journal.IsEmpty() && P->Journal[0].Contains(Prefix));
        int32 Links=0;
        for (const auto& B:Buttons) if (B.Action==A::Journal) ++Links;
        Check(Links==1);
    };
    if (UITestStep==0 && Drawn==Pnl::Slots) { Press(A::Close); return; }
    if (UIFrames==24 && FParse::Param(FCommandLine::Get(),TEXT("QuayCapture")))
    {
        const TCHAR* Name=UITestStep==0?TEXT("Street"):UITestStep==2?TEXT("Work"):
            UITestStep==8?TEXT("Slots"):UITestStep==12?TEXT("Journal"):UITestStep==15?TEXT("Chen"):UITestStep==19?TEXT("Inn"):
            UITestStep==29?TEXT("Guide"):UITestStep==30?TEXT("Park"):UITestStep==34?TEXT("Gym"):
            UITestStep==36?TEXT("GymDone"):UITestStep==43?TEXT("ReadDone"):UITestStep==40?TEXT("Library"):UITestStep==53?TEXT("Quota"):
            UITestStep==72?TEXT("Market"):UITestStep==74?TEXT("Gear"):UITestStep==84?TEXT("Food"):
            UITestStep==86?TEXT("Bag"):UITestStep==93?TEXT("Books"):UITestStep==104?TEXT("Catalog"):nullptr;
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
        Check(S.Meta.Day==2 && S.Economy.Cash==104 && P->ActiveSlot==1 && P->Life->Story.Chapter()==2);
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
    case 34: QuietTraining(TEXT("进入半坡健身房")); Check(P->Room==Gym); Press(A::Talk); break;
    case 35: Press(A::Do); break;
    case 36:
        QuietTraining(TEXT("健身结束"));
        Check(S.Vitals.EnergyCap==103 && S.Vitals.Energy==90 && S.Progress.EnergyGain==3 && S.Meta.Hour==8);
        Press(A::Places); break;
    case 37: Check(P->Room==INDEX_NONE && P->Nearby()==Gym); Press(A::Places); break;
    case 38: Press(A::Go,Books); break;
    case 39: Press(A::Do); break;
    case 40:
    {
        QuietTraining(TEXT("进入索道书局二楼"));
        Check(P->Room==Books);
        const FVector Spot=Project(Origin(Books)+FVector(-40,60,0));
        Click(Spot.X,Spot.Y);
        Check(P->bWalking);
        break;
    }
    case 41: Check(FVector::Dist2D(P->GetActorLocation(),Origin(Books)+FVector(-40,60,0))<5); Press(A::Talk); break;
    case 42: Press(A::Do); break;
    case 43: QuietTraining(TEXT("阅读结束")); Check(S.Vitals.FocusCap==102 && S.Meta.Hour==9); Press(A::Talk); break;
    case 44: Press(A::Do); break;
    case 45: QuietTraining(TEXT("阅读结束")); Check(S.Vitals.FocusCap==104 && S.Progress.FocusGain==4 && S.Vitals.Focus.Get(0)==80); Press(A::Slots); break;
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
        Check(P->NoticeTime<=0 && Drawn==Pnl::Action);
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
        Press(A::Shop); break;
    case 67: Press(A::Transact); break;
    case 68: Check(P->Life->Items.HasPermit("V07") && S.Economy.Cash==74); Press(A::Close); break;
    case 69: Press(A::Close); break;
    case 70: Press(A::Places); break;
    case 71: Press(A::Go,Bazaar); break;
    case 72: Press(A::Do); break;
    case 73: Press(A::Page,1); break;
    case 74:
        if (P->Listings[P->Cursor].Product->Key!="E12")
        {
            const int32 Waist=P->Listings.IndexOfByPredicate([](const auto& L){return L.Product->Key=="E12";});
            Press(A::Pick,Waist);
            --UITestStep;
            break;
        }
        Press(A::Transact); break;
    case 75: Check(S.Economy.Cash==49); Press(A::Bag); break;
    case 76: Press(A::Category,3); break;
    case 77: Press(A::Transact); break;
    case 78: Check(P->Life->Items.Capacity()==10); Press(A::Close); break;
    case 79: Press(A::Places); break;
    case 80: Press(A::Go,Noodles); break;
    case 81: Press(A::Shop); break;
    case 82: Press(A::Category,2); break;
    case 83: Press(A::Pick,2); break;
    case 84: Press(A::Transact); break;
    case 85: Check(S.Economy.Cash==45 && P->Life->Items.Count("C08")==1); Press(A::Bag); break;
    case 86: Press(A::Transact); break;
    case 87: Check(!P->Life->Items.Used() && S.Vitals.Focus.Get(0)==88); Press(A::Close); break;
    case 88: Press(A::Places); break;
    case 89: Press(A::Go,Books); break;
    case 90: Press(A::Shop); break;
    case 91: Press(A::Category,2); break;
    case 92: Press(A::Pick,6); break;
    case 93: Check(P->Listings[P->Cursor].Product->Key=="C14.3"); Press(A::Transact); break;
    case 94: Press(A::Close); break;
    case 95: Press(A::Close); break;
    case 96: Press(A::Slots); break;
    case 97: Press(A::Save,2); break;
    case 98: Press(A::Confirm); break;
    case 99: Press(A::Slots); break;
    case 100: Press(A::Load,2); break;
    case 101: Press(A::Confirm); break;
    case 102: Check(P->Life->Items.Count("C14.3")==1 && P->Life->Items.Capacity()==10 && S.Economy.Cash==37);
        Press(A::Bag); break;
    case 103: Press(A::Catalog); break;
    case 104: Press(A::Page,1); break;
    case 105:
        Check(P->Cursor==12 && P->Life->Items.HasPermit("V07"));
        UE_LOG(LogTemp,Display,TEXT("QUAY UI PASS: day=%d cash=%d rooms=2 stamina=106 focus=104 bag=1/10"),S.Meta.Day,S.Economy.Cash);
        FPlatformMisc::RequestExit(false);
        break;
    }
}

// Runs on dedicated slots only. The fixture supplies savings, not property.
void AQuayHUD::TestHomes(AQuayWalker* P)
{
    auto Fail=[&]{
        UE_LOG(LogTemp,Error,TEXT("QUAY HOMES FAIL step=%d panel=%d room=%d"),UITestStep,int32(Drawn),P->Room);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if (P->bWalking)
    {
        if (++UIFrames>500) Fail();
        return;
    }
    if (++UIFrames<18) return;
    UIFrames=0;
    auto Press=[&](A Action,int32 Index=0)
    {
        for (const auto& Hit:Buttons)
            if (Hit.Action==Action && Hit.Index==Index)
            {
                const auto At=Hit.Bounds.GetCenter();
                Click(At.X,At.Y);
                return;
            }
        Fail();
    };
    auto Check=[&](bool Ok){ if (!Ok) Fail(); };
    if (UITestStep==0 && Drawn==Pnl::Slots) { Press(A::Close); return; }
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayCapture")))
    {
        const auto* Name=UITestStep==11?TEXT("Lease"):UITestStep==14?TEXT("Locker"):
            UITestStep==19?TEXT("Contract"):UITestStep==23?TEXT("First"):
            UITestStep==33?TEXT("Yard"):UITestStep==41?TEXT("Loft"):
            UITestStep==46?TEXT("Terrace"):UITestStep==47?TEXT("HomeMenu"):nullptr;
        if (Name) FScreenshotRequest::RequestScreenshot(FString(TEXT("QuayUI"))+Name,false,false);
    }
    const auto& S=P->Life->Snapshot();
    auto& Assets=P->Life->Assets;
    switch (UITestStep++)
    {
    case 0:
    {
        JiangAn::FSaveGame Seed;
        Seed.Economy.Cash=12000;
        Seed.Progress.Reputation[1]=2;
        P->Life=MakeUnique<JiangAn::FLifeSession>(Seed);
        P->Life->Items.Take("C14.3");
        Press(A::Slots); break;
    }
    case 1: Press(A::Save,1); break;
    case 2: Press(A::Confirm); break;
    case 3: Press(A::Places); break;
    case 4: Press(A::Go,Dock); break;
    case 5: Press(A::EastJob); break;
    case 6: Check(S.Progress.Reputation[1]==3 && S.Economy.Cash==12062); Press(A::Places); break;
    case 7: Press(A::Go,Inn); break;
    case 8: Press(A::Housing); break;
    case 9: Press(A::Lease); break;
    case 10: Press(A::HomeConfirm); break;
    case 11: Check(Assets.Current()==0 && S.Economy.Cash==11422); Press(A::Locker); break;
    case 12: Press(A::Transfer); break;
    case 13: Press(A::Locker,1); break;
    case 14: Check(P->Life->Items.Stored("C14.3")==1); Press(A::Close); break;
    case 15: Press(A::Rest); break;
    case 16: Press(A::Talk); break;
    case 17: Press(A::Housing); break;
    case 18: Press(A::Unit,27); break;
    case 19: Press(A::Downpayment); break;
    case 20: Press(A::HomeConfirm); break;
    case 21: Check(S.Economy.Cash==8922); Press(A::Visit); break;
    case 22: Check(P->Room==27); break;
    case 23: Press(A::Places); break;
    case 24: Press(A::Talk); break;
    case 25: Press(A::Housing); break;
    case 26: Press(A::Unit,27); break;
    case 27: Press(A::Let); break;
    case 28: Press(A::HomeConfirm); break;
    case 29: Check(!Assets.CanEnter(27)); Press(A::Unit,28); break;
    case 30: Press(A::Outright); break;
    case 31: Press(A::HomeConfirm); break;
    case 32: Press(A::Visit); break;
    case 33: Check(P->Room==28 && Assets.Contract(28).Full); Press(A::Places); break;
    case 34: Press(A::Talk); break;
    case 35: Press(A::Housing); break;
    case 36: Press(A::Unit,29); break;
    case 37: Press(A::Downpayment); break;
    case 38: Press(A::HomeConfirm); break;
    case 39: Press(A::Visit); break;
    case 40: Check(P->Room==29); break;
    case 41: Press(A::Talk); break;
    case 42: Press(A::MoveIn); break;
    case 43: Press(A::HomeConfirm); break;
    case 44: Check(Assets.Current()==29 && !Assets.CanRest(29)); Press(A::Stairs); break;
    case 45: Check(P->Room==Terrace); break;
    case 46: Press(A::Talk); break;
    case 47: Press(A::Do); break;
    case 48: Check(S.Meta.Day==2 && S.Economy.Cash==2326); Press(A::Places); break;
    case 49: Press(A::Slots); break;
    case 50: Press(A::Load,1); break;
    case 51: Press(A::Confirm); break;
    case 52:
        Check(P->Room==Terrace && Assets.Current()==29 && Assets.Contract(27).Let &&
            S.Economy.Cash==2326 && P->Life->Items.Stored("C14.3")==1 && Assets.CanRest(29));
        UE_LOG(LogTemp,Display,TEXT("QUAY HOMES PASS: day=%d cash=%d home=%d"),S.Meta.Day,S.Economy.Cash,Assets.Current());
        FPlatformMisc::RequestExit(false); break;
    }
}

void AQuayHUD::TestDecor(AQuayWalker* P)
{
    struct FPress { A Action; int Index=0; const TCHAR* Capture=nullptr; };
    static const FPress Steps[]={
        {A::Slots},{A::Save,2},{A::Confirm},{A::Places},{A::Go,Bazaar},{A::Outing},
        {A::Photo,1,TEXT("Tickets")},{A::Movie,101},{A::Close},{A::Close},
        {A::Places},{A::Go,Inn},{A::Housing},{A::Unit,29},{A::Visit},{A::Talk},{A::Decor},
        {A::SelectPart,3,TEXT("Renovate")},{A::ApplyPart},{A::Style,1},{A::Decor,1},
        {A::SelectPart,1},{A::ApplyPart},{A::ApplyPart},{A::SelectPart,6},{A::ApplyPart},{A::ApplyPart},
        {A::DecorPage,1},{A::SelectPart,14},{A::ApplyPart},{A::ApplyPart},
        {A::SelectPart,16},{A::ApplyPart},{A::ApplyPart},{A::DecorPage,1, TEXT("Furniture")},
        {A::SelectPart,19},{A::ApplyPart},{A::ApplyPart},{A::SelectPart,21},{A::ApplyPart},{A::ApplyPart},
        {A::Decor,2},{A::SelectPart,1},{A::ApplyPart},{A::SelectPart,7},{A::ApplyPart},
        {A::SelectSlot,7},{A::SelectPart,17},{A::ApplyPart,0,TEXT("Display")},{A::Decor},
        {A::Locker},{A::Transfer},{A::Close},{A::Close},{A::LeaveRoom},
        {A::Places},{A::Go,Chen},{A::Invite},{A::Places},{A::Go,Inn},{A::Housing},{A::Unit,29},{A::Visit},
        {A::Talk},{A::Do},{A::Slots},{A::Load,2},{A::Confirm},{A::None,0,TEXT("Furnished")}
    };
    // Extend the same household, locker and active slot into a driving day.
    static const FPress Continue[]={
        {A::Places,0,TEXT("R3Loft")},{A::Places},{A::Go,Bazaar},{A::Travel},{A::Inspect,2},{A::Deal},{A::ConfirmDeal},
        {A::Travel,1},{A::Inspect,2},{A::Deal},{A::ConfirmDeal},{A::PetCare},{A::PetCare,1},{A::PetCare,2},
        {A::Close},{A::Travel},{A::Access},{A::Board},{A::Freight},{A::Cargo,4},{A::HeadTo,2},
        {A::DropOff,0,TEXT("R3Arrival")},{A::Board},{A::BackToStreet},{A::Talk},{A::Housing},{A::Unit,29},
        {A::Visit},{A::Talk},{A::Do},{A::Slots},{A::Load,2},{A::Confirm},{A::None,0,TEXT("R3Morning")}
    };
    const bool Full=FParse::Param(FCommandLine::Get(),TEXT("QuayR3Test"));
    constexpr int Split=UE_ARRAY_COUNT(Steps)-1;
    auto Fail=[&]{
        UE_LOG(LogTemp,Error,TEXT("QUAY DECOR FAIL step=%d panel=%d room=%d"),UITestStep,int32(Drawn),P->Room);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if (P->bWalking || P->RoadGoal>=0) { if (++UIFrames>1700) Fail(); return; }
    if (++UIFrames<15) return;
    UIFrames=0;
    if (!UITestStep && Drawn==Pnl::Slots) { P->Act(A::Close); return; }
    if (!UITestStep)
    {
        JiangAn::FSaveGame Seed;
        Seed.Economy.Cash=18000;
        Seed.Progress.Reputation[1]=3;
        Seed.Assets["r3.friend.chen"]=4;
        P->Life=MakeUnique<JiangAn::FLifeSession>(Seed);
        P->Life->Assets.Buy(29,true);
        P->Life->Assets.MoveIn(29);
        P->Life->Items.Take("C14.1");
        P->Life->Items.Take("C08");
    }
    if (UITestStep>=Split+(Full?UE_ARRAY_COUNT(Continue):1)) return;
    const auto& Step=Full && UITestStep>=Split?Continue[UITestStep-Split]:Steps[UITestStep];
    if (Step.Capture && FParse::Param(FCommandLine::Get(),TEXT("QuayCapture")))
        FScreenshotRequest::RequestScreenshot(FString(TEXT("QuayUI"))+Step.Capture,false,false);
    if (UITestStep==Split)
    {
        const auto& H=P->Life->Home;
        const auto& S=P->Life->Snapshot();
        if (P->Room!=29 || H.Level(29)!=3 || H.Style(29)!=1 || H.Slots(29)!=12 || H.At(29,1)!=1 ||
            H.At(29,2)!=7 || H.At(29,7)!=17 || H.VisitToday()!=2 || H.Friendship()!=5 ||
            P->Life->Items.Stored("C08",29)!=1 || S.Meta.Day!=2 || S.Vitals.MoodCap!=113 ||
            S.Economy.Cash!=9045) { Fail(); return; }
        UE_LOG(LogTemp,Display,TEXT("QUAY DECOR PASS day=%d cash=%d moodCap=%d"),S.Meta.Day,S.Economy.Cash,S.Vitals.MoodCap);
    }
    if (Step.Action==A::None)
    {
        if (Full)
        {
            const auto& L=*P->Life;
            const auto& S=L.Snapshot();
            const auto Car=L.Assets.Car();
            const auto Pet=L.Assets.Pet();
            if (P->Room!=29 || P->ActiveSlot!=2 || S.Meta.Day!=3 || S.Economy.Cash!=8380 || S.Vitals.MoodCap!=113 ||
                L.Assets.Current()!=29 || !L.Items.HasPermit("V03") || !L.Items.HasPermit("V04") ||
                L.Home.Shown(29)!=3 || L.Home.At(29,7)!=17 || L.Items.Stored("C08",29)!=1 ||
                L.Home.Friendship()!=5 || Car.Id!=2 || Car.Distance!=L.Assets.RoadLength || Car.Cargo ||
                Pet.Id!=2 || Pet.Trust!=2 || Pet.Food!=70 || Pet.Fed) { Fail(); return; }
            UE_LOG(LogTemp,Display,TEXT("QUAY R3 PASS slot=3 day=%d cash=%d home=29 shown=3 locker=1 parked=%d pet=%d"),
                S.Meta.Day,S.Economy.Cash,Car.Distance,Pet.Id);
        }
        ++UITestStep;
        FPlatformMisc::RequestExit(false);
        return;
    }
    for (const auto& Button:Buttons)
    {
        if (Button.Action!=Step.Action || Button.Index!=Step.Index) continue;
        auto Center=Button.Bounds.GetCenter();
        Click(Center.X,Center.Y);
        ++UITestStep;
        return;
    }
    Fail();
}

void AQuayHUD::TestTravel(AQuayWalker* P)
{
    struct FPress { A Action; int Index=0; const TCHAR* Capture=nullptr; };
    static const FPress Steps[]={
        {A::Places},{A::Go,Bazaar},{A::Travel},{A::Inspect,2},{A::Deal,0,TEXT("Garage")},{A::ConfirmDeal},
        {A::Travel,1},{A::Inspect,2},{A::Deal,0,TEXT("Puppy")},{A::ConfirmDeal},{A::PetCare},{A::PetCare,1},
        {A::PetCare,2},{A::Close,0,TEXT("Buddy")},{A::Travel,0,TEXT("WalkDog")},{A::Access},{A::Board},
        {A::Freight},{A::Cargo,4,TEXT("LoadCar")},{A::HeadTo,2},{A::HeadTo,0},{A::Slots,0,TEXT("Ride")},
        {A::Save,0},{A::Confirm},{A::Board},{A::Slots},{A::Load,0},{A::Confirm},{A::HeadTo,2},
        {A::DropOff,0,TEXT("South")},{A::Board},{A::BackToStreet},{A::Talk},{A::Do},
        {A::Slots},{A::Load,0},{A::Confirm},{A::Travel},{A::Access},{A::HeadTo,3},{A::Board},{A::UTurn},
        {A::HeadTo,1},{A::None}
    };
    if (UITestStep>=UE_ARRAY_COUNT(Steps)) return;
    const auto& Step=Steps[UITestStep];
    auto Fail=[&]{
        const auto& S=P->Life->Snapshot();
        UE_LOG(LogTemp,Error,TEXT("QUAY TRAVEL FAIL step=%d panel=%d day=%d cash=%d pos=%.1f drive=%d cargo=%d food=%d"),
            UITestStep,int32(Drawn),S.Meta.Day,S.Economy.Cash,P->RoadAt,P->bDriving,P->Life->Assets.Car().Cargo,P->Life->Assets.Pet().Food);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    const bool Brake=Step.Action==A::HeadTo && !Step.Index;
    if (P->bWalking || (P->RoadGoal>=0 && (!Brake || P->RoadAt<4400))) { if (++UIFrames>1700) Fail(); return; }
    if (++UIFrames<10) return;
    UIFrames=0;
    if (!UITestStep && Drawn==Pnl::Slots) { P->Act(A::Close); return; }
    if (!UITestStep)
    {
        JiangAn::FSaveGame Seed;
        Seed.Meta.Day=23;
        Seed.Economy.Cash=5000;
        P->Life=MakeUnique<JiangAn::FLifeSession>(Seed);
    }
    if (Step.Capture && FParse::Param(FCommandLine::Get(),TEXT("QuayCapture")))
        FScreenshotRequest::RequestScreenshot(FString(TEXT("QuayUI"))+Step.Capture,false,false);
    const auto Car=P->Life->Assets.Car();
    const auto Pet=P->Life->Assets.Pet();
    if (Step.Action==A::HeadTo && Step.Index==2 && (!P->bDriving || P->Nearby(false)!=INDEX_NONE ||
        Car.Cargo!=4 || (UITestStep>20 && (Car.Distance<4400 || Car.Distance>4500 || P->WaitAt!=0 || P->WaitLane!=115 || !P->Buddy || FVector::Dist(P->Buddy->GetActorLocation(),P->GetActorLocation())<2000)))) { Fail(); return; }
    if (Step.Action==A::Travel && UITestStep>20)
    {
        const auto& S=P->Life->Snapshot();
        if (P->bRoad || P->bDriving || P->Nearby()!=Inn || Car.Id!=2 || Car.Cargo || Car.Distance!=P->Life->Assets.RoadLength ||
            Pet.Id!=2 || Pet.Food!=70 || Pet.Trust!=2 || Pet.Fed || S.Meta.Day!=24 || S.Economy.Cash!=4315)
            { Fail(); return; }
        UE_LOG(LogTemp,Display,TEXT("QUAY TRAVEL RELOAD day=%d cash=%d parked=%d food=%d trust=%d"),
            S.Meta.Day,S.Economy.Cash,Car.Distance,Pet.Food,Pet.Trust);
    }
    if (Step.Action==A::None)
    {
        if (!P->bDriving || Car.Distance || Car.Heading!=-1) { Fail(); return; }
        // Reverse away from the abutment, change lane, then test a manual impact.
        for (int I=0;I<27;++I) P->RoadTick(1.f/30,-1,1);
        if (P->RoadAt<250 || P->RoadLane!=-146) { Fail(); return; }
        for (int I=0;I<85 && P->bDriving;++I) P->RoadTick(1.f/30,1,0);
        P->Act(A::Board);
        if (P->bDriving || P->Life->Assets.Car().Ready(24) || P->Life->Snapshot().Economy.Cash!=4295 ||
            !P->WriteSlot() || !P->ReadSlot() || P->Life->Assets.Car().RepairDay!=24) { Fail(); return; }
        UE_LOG(LogTemp,Display,TEXT("QUAY TRAVEL PASS return=1 repair=20 parked=0 day=24 cash=4295"));
        ++UITestStep;
        FPlatformMisc::RequestExit(false);
        return;
    }
    for (const auto& Button:Buttons)
    {
        if (Button.Action!=Step.Action || Button.Index!=Step.Index) continue;
        const auto Center=Button.Bounds.GetCenter();
        Click(Center.X,Center.Y);
        ++UITestStep;
        return;
    }
    Fail();
}

void AQuayHUD::TestActivities(AQuayWalker* P)
{
    struct FPress { A Action; int Index=0; const TCHAR* Capture=nullptr; };
    static const FPress Steps[]={
        {A::Places},{A::Go,Inn},{A::Close},{A::Activities,INDEX_NONE},{A::Recipe,7},{A::Produce,0,TEXT("Recipe")},
        {A::Bag,0,TEXT("Meal")},{A::Category,2},{A::Transact},{A::Close},{A::Activities,INDEX_NONE},{A::Activities,2},{A::Produce},
        {A::Close},{A::Activities,INDEX_NONE},{A::Recipe,3},{A::Produce},{A::Close,0,TEXT("Fishing")},
        {A::Menu},{A::People},{A::People,14},{A::Chat},{A::Assist,0,TEXT("People")},{A::Close},
        {A::Menu},{A::Chapter},{A::SelectEnding,7,TEXT("Chapter")},{A::Close,0,TEXT("Stay")},{A::Close},
        {A::Slots},{A::Save,0},{A::Confirm},{A::Slots},{A::Load,0},{A::Confirm},{A::None}
    };
    if (UITestStep>=UE_ARRAY_COUNT(Steps)) return;
    const auto& Step=Steps[UITestStep];
    auto Fail=[&]{
        UE_LOG(LogTemp,Error,TEXT("QUAY ACTIVITY FAIL step=%d panel=%d"),UITestStep,int32(Drawn));
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if (P->bWalking) { if (++UIFrames>800) Fail(); return; }
    if (++UIFrames<14) return;
    UIFrames=0;
    if (!UITestStep && Drawn==Pnl::Slots) { P->Act(A::Close); return; }
    if (!UITestStep)
    {
        JiangAn::FSaveGame Seed;
        Seed.Vitals.Energy=95;
        Seed.Vitals.Food=30;
        Seed.Economy.Cash=2000;
        P->Life=MakeUnique<JiangAn::FLifeSession>(Seed);
        P->Life->Assets.Rent();
        P->Life->Activities.SeedFishing(2);
        for (auto Id:{"M03","M08","M10","V07"}) P->Life->Items.Take(Id);
    }
    if (Step.Capture && FParse::Param(FCommandLine::Get(),TEXT("QuayCapture")))
        FScreenshotRequest::RequestScreenshot(FString(TEXT("QuayUI"))+Step.Capture,false,false);
    if (Step.Action==A::None)
    {
        const auto& S=P->Life->Snapshot();
        const auto* Angler=P->Life->Relations.Get(TEXT("angler"));
        if (P->Life->Story.Ending()!=JiangAn::EEnding::None || Angler->ChatDay!=1 || Angler->Debt!=31 ||
            S.Vitals.Food!=90 || S.Vitals.Energy!=88 || P->Life->Items.Count("dish.8") ||
            !P->Life->Items.Count("memory.24") || P->Life->Activities.FishCount()!=1 ||
            S.Meta.Hour!=9 || S.Progress.HalfHour!=1) { Fail(); return; }
        UE_LOG(LogTemp,Display,TEXT("QUAY ACTIVITY PASS food=90 energy=88 fish=1 reload=1 chat=1 help=1 ending_cancel=1"));
        ++UITestStep;
        FPlatformMisc::RequestExit(false);
        return;
    }
    for (const auto& B:Buttons)
    {
        if (B.Action!=Step.Action || B.Index!=Step.Index) continue;
        const auto Center=B.Bounds.GetCenter();
        Click(Center.X,Center.Y);
        ++UITestStep;
        return;
    }
    Fail();
}

void AQuayHUD::TestStage(AQuayWalker* P)
{
    struct FPress { A Action; int Index=0; const TCHAR* Capture=nullptr; };
    static const FPress Steps[]={
        {A::Menu},{A::Portrait},{A::Scene,0,TEXT("StageRiver")},{A::Pose,1},
        {A::Rotate,1,TEXT("StageCrane")},{A::Lens,1},{A::Pose,2},{A::Scene,2},
        {A::Pose,3,TEXT("StageTea")},{A::Snap},{A::Close},{A::Close},{A::None}
    };
    if (UITestStep>=UE_ARRAY_COUNT(Steps) || ++UIFrames<30) return;
    UIFrames=0;
    if (!UITestStep && Drawn==Pnl::Slots) { P->Act(A::Close); return; }
    const auto& Step=Steps[UITestStep];
    const auto& S=P->Life->Snapshot();
    auto Fail=[&]{
        UE_LOG(LogTemp,Error,TEXT("QUAY STAGE FAIL step=%d panel=%d cash=%d hour=%d saved=%d"),
            UITestStep,int32(Drawn),S.Economy.Cash,S.Meta.Hour,P->bShotSaved);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if (Step.Capture && FParse::Param(FCommandLine::Get(),TEXT("QuayCapture")))
        FScreenshotRequest::RequestScreenshot(FString(TEXT("QuayUI"))+Step.Capture,false,false);
    if (Step.Action==A::Close && Drawn==Pnl::Portrait &&
        (!P->Town->InStudio() || P->Town->Studio.StudioPose!=3 || P->Town->Photo.Backdrop!=2 ||
        !FMath::IsNearlyEqual(P->Town->Photo.Zoom,1.1f) || P->Town->Photo.Yaw!=10 ||
        !P->bShotSaved || IFileManager::Get().FileSize(*P->ShotPath)<=0)) { Fail(); return; }
    if (Step.Action==A::None)
    {
        if (Drawn!=Pnl::Street || P->Town->InStudio() || !P->Body->GetRelativeTransform().Equals(P->StreetBody)
            || P->View->FieldOfView!=72 || !P->GetActorLocation().Equals(FVector(0,-850,0))
            || S.Meta.Hour!=7 || S.Meta.Day!=1 || S.Economy.Cash!=40 || !S.Inventory.empty())
            { Fail(); return; }
        UE_LOG(LogTemp,Display,TEXT("QUAY STAGE PASS scenes=3 poses=4 saved=1 restored=1"));
        ++UITestStep;
        FPlatformMisc::RequestExit(false);
        return;
    }
    for (const auto& B:Buttons)
    {
        if (B.Action!=Step.Action || B.Index!=Step.Index) continue;
        const auto Center=B.Bounds.GetCenter();
        Click(Center.X,Center.Y);
        ++UITestStep;
        return;
    }
    Fail();
}

void AQuayHUD::TestPier(AQuayWalker* P)
{
    struct FPress { A Action; int Index=0; const TCHAR* Capture=nullptr; };
    static const FPress Steps[]={
        {A::Travel},{A::Access,1},{A::Pier},{A::Ticket},{A::PierStory},{A::Rod},{A::Bait},{A::PierChat},
        {A::Berth,6,TEXT("Kiosk")},{A::Shrimp},{A::CastRod},{A::CastRod,0,TEXT("Jetty")},
        {A::PierStory},{A::Berth,0},{A::PierStory},{A::Berth,7},{A::PierStory},{A::Berth,0},
        {A::PierStory},{A::Rod},{A::SellFish,24},{A::Berth,4},{A::CastRod},{A::CastRod},
        {A::Close,0,TEXT("RiverFish")},{A::Slots},{A::Save,1},{A::Confirm},{A::Slots},{A::Load,1},{A::Confirm},
        {A::BackToStreet},{A::None}
    };
    if (UITestStep>=UE_ARRAY_COUNT(Steps)) return;
    const auto& Step=Steps[UITestStep];
    auto Fail=[&]{
        UE_LOG(LogTemp,Error,TEXT("QUAY PIER FAIL step=%d panel=%d berth=%d cash=%d stage=%d reason=%s"),
            UITestStep,int32(Drawn),P->Berth,P->Life->Snapshot().Economy.Cash,
            P->Life->Relations.Get(TEXT("angler"))->Stage,*P->PierNote);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if (++UIFrames>500) { Fail(); return; }
    if (P->Berth!=P->TargetBerth || UIFrames<14) return;
    if (P->bCasting && (P->Pointer()<42 || P->Pointer()>58)) return;
    UIFrames=0;
    if (!UITestStep && Drawn==Pnl::Slots) { P->Act(A::Close); return; }
    if (!UITestStep)
    {
        JiangAn::FSaveGame Seed;
        Seed.Meta.Hour=18;
        Seed.Economy.Cash=100;
        Seed.Assets["quay.rain"]=1;
        for (const char* Axis:{"r","c","d"}) Seed.Assets[std::string("r4.person.angler.")+Axis]=91;
        P->Life=MakeUnique<JiangAn::FLifeSession>(Seed);
        P->Life->Activities.SeedFishing(2);
        P->Life->Items.Take("V07");
    }
    if (Step.Capture && FParse::Param(FCommandLine::Get(),TEXT("QuayCapture")))
        FScreenshotRequest::RequestScreenshot(FString(TEXT("QuayUI"))+Step.Capture,false,false);
    if (Step.Action==A::None)
    {
        const auto& S=P->Life->Snapshot();
        const auto Gear=P->Life->Activities.PierStatus();
        if (P->bRoad || P->Nearby()!=Inn || P->FishingPole->IsVisible() || !Gear.OldRod || Gear.Rented ||
            Gear.Bait!=3 || !Gear.Ticket || P->ActiveSlot!=1 || S.Economy.Cash!=102 || S.Meta.Hour!=20 ||
            P->Life->Activities.FishCount()!=1 || P->Life->Items.Count("memory.25")!=1 ||
            P->Life->Items.Count("memory.24") || P->Life->Relations.Get(TEXT("angler"))->ChatDay!=1 ||
            P->Life->Relations.Get(TEXT("angler"))->Respect!=91 || !S.Assets.count("r4.pier.first"))
            { Fail(); return; }
        UE_LOG(LogTemp,Display,TEXT("QUAY PIER PASS cash=102 oldrod=1 rare=1 sold=1 catalog=1 reload=1"));
        ++UITestStep;
        FPlatformMisc::RequestExit(false);
        return;
    }
    for (const auto& B:Buttons)
    {
        if (B.Action!=Step.Action || B.Index!=Step.Index) continue;
        const auto Center=B.Bounds.GetCenter();
        Click(Center.X,Center.Y);
        ++UITestStep;
        return;
    }
    Fail();
}

void AQuayHUD::TestStoryRoutes(AQuayWalker* P)
{
    using namespace JiangAn;
    struct FPress { A Action; int Index=0; };
    static const FPress Steps[]={
        {A::Menu},{A::Chapter},{A::Routes},{A::Crossing,0},{A::Crossing,0},{A::Crossing,1},{A::Crossing,2},
        {A::MarketBatch,0},{A::MarketBatch,0},{A::MarketBatch,2},{A::MarketBatch,2},
        {A::MarketBatch,2},{A::MarketBatch,2},{A::MarketBatch,2},{A::MarketBatch,2},
        {A::MarketBatch,2},{A::MarketBatch,2},{A::MarketBatch,3},{A::Close},{A::Close},
        {A::Menu},{A::People},{A::People,10},{A::SideStory},{A::Close},{A::Menu},{A::Chapter},
        {A::ContinueQuest},{A::SelectEnding,7},{A::EndStory},{A::SecondRun,1},{A::Close},
        {A::SecondRun,1},{A::Confirm},{A::Slots},{A::Load,1},{A::Confirm},{A::None}
    };
    if (UITestStep>=UE_ARRAY_COUNT(Steps)) return;
    auto Fail=[&]{
        UE_LOG(LogTemp,Error,TEXT("QUAY STORY FAIL step=%d panel=%d chapter=%d cash=%d note=%s"),
            UITestStep,int32(Drawn),P->Life->Story.Chapter(),P->Life->Snapshot().Economy.Cash,*P->StoryNote);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if (P->bWalking) { if (++UIFrames>1500) Fail(); return; }
    if (++UIFrames<10) return;
    UIFrames=0;
    if (!UITestStep && Drawn==Pnl::Slots) { P->Act(A::Close); return; }
    if (!UITestStep)
    {
        FSaveGame S;
        S.Story.Story=18;
        S.Meta.Hour=17;
        S.Economy.Cash=1840;
        S.Economy.Skill=7;
        S.Progress.Reputation[1]=5;
        S.Assets["r4.bank"]=1;
        S.Assets["r4.person.wu.friend"]=2;
        S.Assets["r4.person.seller.r"]=86;
        S.Assets["r4.person.seller.c"]=86;
        S.Assets["r4.person.seller.d"]=86;
        P->Life=MakeUnique<FLifeSession>(S);
        auto& Q=P->Life->Story;
        if (!Q.Advance(Q.Target()).Ok || !Q.Advance(Q.Target()).Ok ||
            !P->Life->Relations.NextEvent(TEXT("seller"),true).Ok) { Fail(); return; }
    }
    const auto& S=P->Life->Snapshot();
    const auto& Step=Steps[UITestStep];
    if (Step.Action==A::SelectEnding && (P->Life->Story.Chapter()!=8 || S.Economy.Cash!=1006)) { Fail(); return; }
    if (Step.Action==A::SecondRun && (P->Life->Story.Ending()!=EEnding::Leave || !P->WriteSlot())) { Fail(); return; }
    if (Step.Action==A::None)
    {
        FSaveGame Old;
        if (!FSaveSystem::Load(P->SlotPath(0),Old) || !Old.Assets.count("r4.ending") ||
            Old.Meta.Playthrough!=1 || P->ActiveSlot!=1 || S.Meta.Playthrough!=2 || S.Economy.Cash!=300 ||
            S.Economy.Skill!=3 || S.Progress.Reputation[1]!=4 || P->Life->Story.Chapter()!=1 ||
            P->Life->Story.Ending()!=EEnding::None || P->Life->Relations.Friendship(TEXT("wu"))!=2)
            { Fail(); return; }
        UE_LOG(LogTemp,Display,TEXT("QUAY STORY PASS routes=3 market=8 chapter=8 oldslot=1 second=2 cash=300 skill=3 reload=1"));
        ++UITestStep;
        FPlatformMisc::RequestExit(false);
        return;
    }
    for (const auto& B:Buttons)
    {
        if (B.Action!=Step.Action || B.Index!=Step.Index) continue;
        const auto Center=B.Bounds.GetCenter();
        Click(Center.X,Center.Y);
        ++UITestStep;
        return;
    }
    Fail();
}

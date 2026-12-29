#include "Studio.h"
#include "TownStage.h"
#include "RiverMode.h"
#include "Camera/CameraComponent.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

void FStudio::Pose(int32 Index)
{
    StudioPose=FMath::Clamp(Index,0,3);
    StudioCycle=StudioPose==3?1.5f*PI:0.f;
}

void FStudio::Step(float Seconds)
{
    if (StudioPose==1 || StudioPose==2)
        StudioCycle=FMath::Fmod(StudioCycle+Seconds*(StudioPose==1?6.f:10.f),2.f*PI);
}

void FStudio::MatchReference() { Pose(3); }

void AQuayWalker::PortraitControl(EQuayAction Action,int32 Index)
{
    using A=EQuayAction;
    using P=EQuayPanel;
    if (!Town || bRoad || bTakingShot) return;
    if (Action==A::Portrait)
    {
        if (Panel!=P::Street && Panel!=P::Menu && Panel!=P::Outing) return;
        PortraitReturn=Panel;
        StreetBody=Body->GetRelativeTransform();
        ShotPath.Reset();
        bShotSaved=false;
        Show(P::Portrait);
        Town->EnterPhoto(0);
        Town->PhotoBackdrop(1);
        Town->PhotoCamera(0,1);
        Town->Studio.Pose(0);
        NoticeTime=0;
        View->SetFieldOfView(53);
        return;
    }
    if (Panel!=P::Portrait) return;
    const auto& Photo=Town->Photo;
    switch (Action)
    {
    case A::Scene: Town->PhotoBackdrop(Index); break;
    case A::Pose:
        if (Index==3) Town->MatchReference();
        else Town->Studio.Pose(Index);
        break;
    case A::Rotate: Town->PhotoCamera(Photo.Yaw+Index*10.f,Photo.Zoom); break;
    case A::Lens: Town->PhotoCamera(Photo.Yaw,Photo.Zoom+Index*.1f); break;
    case A::Snap:
    {
        if (FScreenshotRequest::IsScreenshotRequested()) break;
        const bool Test=FParse::Param(FCommandLine::Get(),TEXT("QuayStageTest"));
        const FString File=Test?TEXT("QuayUIPortrait.png"):FString::Printf(TEXT("JiangAn_%s_%s.png"),
            *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")),*FGuid::NewGuid().ToString().Left(8));
        ShotPath=FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir()/File);
        bShotQueued=true;
        bTakingShot=true;
        break;
    }
    default: break;
    }
}

void AQuayWalker::StudioView()
{
    auto& Stage=Town->Studio;
    const auto& Photo=Town->Photo;
    Stage.Step(FMath::Min(.1f,GetWorld()->GetDeltaSeconds()));
    const bool Run=Stage.StudioPose==2;
    const float Swing=Run?40.f:Stage.StudioPose==1?25.f:0.f;
    Traveler.Stride(Stage.StudioCycle,Swing);
    const float Bounce=Swing>0?FMath::Square(FMath::Cos(Stage.StudioCycle))*(Run?5.f:2.f):0.f;
    Body->SetWorldLocationAndRotation(Photo.Origin()+FVector(0,0,Bounce),
        FRotator(0,Stage.StudioPose==3?90:180,0));
    const auto Camera=Photo.Camera(Photo.Origin()+FVector(0,0,83+FMath::Max(0.f,Photo.Zoom-1)*88));
    View->SetWorldLocationAndRotation(Camera.GetLocation(),Camera.GetRotation());
}

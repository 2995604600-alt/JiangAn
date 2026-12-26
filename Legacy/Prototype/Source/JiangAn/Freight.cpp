#include "Freight.h"
#include "Misc/FileHelper.h"

namespace {
FString ReadyForLift(const FLife& L,int Kind,bool Demo)
{
 if(Kind<0||Kind>2)return TEXT("请先看清货单。");
 if(Demo)return {};
 if(L.Story!=18||L.Hour>20)return TEXT("正式装船需复航，最晚 20 点开工。");
 if(L.Energy<13||L.Food<11||L.Mood<10)return TEXT("需要体力 13、饱腹 11、心情 10。");
 if(L.Cash<FFreight::Cost(Kind))return TEXT("垫款不足，零件单免垫款。");
 if(L.Cash>999999850||L.Freight.Total>999999850)return TEXT("账本已满，无法接单。");
 return {};
}
}
FString FFreight::Begin(const FLife& L,int Kind,bool Preview)
{
 if(Active())return TEXT("吊车正在使用。");
 auto Why=ReadyForLift(L,Kind,Preview);
 if(!Why.IsEmpty())return Why;
 *this=FFreight{};Type=Kind;Day=L.Day;Hour=L.Hour;Demo=Preview;
 Phase=ELiftPhase::Seek;return {};
}
void FFreight::Guide()
{
 if(Phase!=ELiftPhase::Seek)return;
 Auto=true;Precise=false;
}
bool FFreight::Aligned() const
{
 return Phase==ELiftPhase::Seek&&(Target()-Hook()).Size()<=31&&Velocity.Size()<55&&Swing.Size()<17&&Drift.Size()<65;
}
bool FFreight::Engage()
{
 if(Phase!=ELiftPhase::Seek)return false;
 if(!Aligned()){Precise=false;Errors++;return false;}
 Phase=ELiftPhase::Lower;Auto=false;return true;
}
bool FFreight::Step(float Dt,FVector2D Input,bool Brake,FLife& L)
{
 if(!Active()||Dt<=0)return true;
 if(Phase==ELiftPhase::Seek){
  if(!Input.IsNearlyZero())Auto=false;
  // Driven, damped pendulum in centimetres. Substep so low frame rates remain stable.
  int N=FMath::Max(1,FMath::CeilToInt(Dt*120));
  double H=Dt/N;
  for(int I=0;I<N;I++){
   auto Want=Auto?((Target()-Rail)*4.7).GetClampedToMaxSize(365.):Input.GetSafeNormal()*(Brake?100.:344.);
   auto Prev=Velocity;
   Velocity+=(Want-Velocity)*(1-FMath::Exp(-H*(Brake?16.:8.2)));
   auto Next=Rail+Velocity*H;
   Rail={FMath::Clamp(Next.X,-395.,395.),FMath::Clamp(Next.Y,-147.,183.)};
   if(Next.X!=Rail.X)Velocity.X=0;
   if(Next.Y!=Rail.Y)Velocity.Y=0;
   Drift-=(Velocity-Prev)*.64;
   Drift-=((Swing*(Loaded?9.3:12.1))+Drift*(Auto||Brake?6.35:2.9))*H;
   Swing=(Swing+Drift*H).GetClampedToMaxSize(52.);
  }
  if(Auto&&(Target()-Rail).Size()<1&&Swing.Size()<1&&Drift.Size()<3)Auto=false;
  return true;
 }
 if(Phase==ELiftPhase::Raise){
  Z=FMath::Min(179.f,Z+253.f*Dt);
  if(Z>=179)Phase=ELiftPhase::Seek;
  return true;
 }
 double Blend=1-FMath::Exp(-13.*Dt);
 Rail=FMath::Lerp(Rail,Target(),Blend);
 Swing*=1.-Blend;Drift=Velocity=FVector2D::ZeroVector;
 float Stop=Loaded?77:65;
 Z=FMath::Max(Stop,Z-217*Dt);
 if(Z>Stop)return true;
 Rail=Target();Swing=FVector2D::ZeroVector;
 if(!Loaded){Loaded=true;Phase=ELiftPhase::Raise;return true;}
 if(L.Day!=Day||L.Hour!=Hour||!ReadyForLift(L,Type,Demo).IsEmpty()){
  *this=FFreight{};return false;
 }
 Loaded=false;Stars+=int(Precise);Precise=true;
 if(++Count<2){Phase=ELiftPhase::Raise;return true;}
 if(!Demo){
  L.Cash+=Net();L.Hour+=2;L.Energy-=13;L.Food-=11;L.Mood=FMath::Min(100,L.Mood+4+Stars);
  if(Stars==2)L.Bond[5]=FMath::Min(5,L.Bond[5]+1);
  auto& F=L.Freight;
  F.Trips++;F.Total+=Net();F.Day=Day;F.Hour=L.Hour;F.Type=Type;F.Stars=Stars;F.Paid=Net();
 }
 Phase=ELiftPhase::Idle;return true;
}
bool FFreight::Test()
{
 int Cases=0;
 for(int D=1;D<=6;D++)for(int H:{7,12,20})for(int T=0;T<3;T++)for(int Mask=0;Mask<4;Mask++)for(int Trial=0;Trial<2;Trial++){
  FLife L;L.Day=D;L.Hour=H;L.Story=Trial?0:18;
  FFreight F;
  if(!F.Begin(L,T,Trial!=0).IsEmpty()||F.Begin(L,T,false).IsEmpty())return false;
  int Exact=0;
  for(int I=0;I<2;I++){
   bool Miss=(Mask&(1<<I))!=0;
   Exact+=int(!Miss);
   if(Miss&&F.Engage())return false;
   for(int Pick=0;Pick<2;Pick++){
    F.Rail=F.Target();
    if(!F.Engage()||F.Engage())return false;
    if(Pick&&I&&!Trial){
     auto Copy=F;auto Changed=L;Changed.Energy=12;
     for(int K=0;K<10&&Copy.Active();K++)Copy.Step(.1f,{},false,Changed);
     if(Copy.Active()||Changed.Cash!=60||Changed.Freight.Trips)return false;
    }
    for(int K=0;K<20&&F.Active()&&F.Phase!=ELiftPhase::Seek;K++)if(!F.Step(.1f,{},false,L))return false;
    if(!I&&(L.Cash!=60||L.Hour!=H||L.Freight.Trips!=0))return false;
   }
  }
  int Net=57+((D+H/2)%3==T?13:0)+(D%3==0?(T==2?-15:7):0)+(6+6*T)*Exact;
  if(F.Active()||F.Engage()||F.Stars!=Exact||L.Hour!=H+(Trial?0:2)||L.Cash!=60+(Trial?0:Net)||
     L.Freight.Total!=(Trial?0:Net)||L.Freight.Trips!=1-Trial||L.Bond[5]!=int(!Trial&&Exact==2))return false;
  Cases++;
 }
 FLife Bad;FFreight F;
 if(F.Begin(Bad,0,false).IsEmpty())return false;
 Bad.Story=18;Bad.Cash=51;
 if(F.Begin(Bad,2,false).IsEmpty())return false;
 Bad.Hour=21;if(F.Begin(Bad,0,false).IsEmpty())return false;
 for(int FPS:{10,30,60,144}){
  FLife L;FFreight TestLift;
  TestLift.Begin(L,2,true);
  for(int T=0;T<FPS*3;T++)TestLift.Step(1.f/FPS,FVector2D(1,-1),false,L);
  if(TestLift.Rail.X>395||TestLift.Rail.Y< -147)return false;
  TestLift.Guide();
  for(int T=0;T<FPS*6;T++)TestLift.Step(1.f/FPS,{},false,L);
  if(!TestLift.Aligned()||TestLift.Swing.Size()>.35)return false;
 }
 // Exercise the JA5 -> JA6 transition, two loads, damaged data and fallback.
 FString Path=FPaths::ProjectSavedDir()/TEXT("RecoveryTests")/FGuid::NewGuid().ToString();
 if(!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true))return false;
 FLife A,B;A.Story=18;A.Hour=8;
 if(!A.Save(Path)||!B.Load(Path)||B.Freight.Trips)return false;
 for(int N=1;N<=2;N++){
  auto& R=A.Freight;
  A.Hour+=2;R.Trips++;R.Day=A.Day;R.Hour=A.Hour;R.Type=N;R.Stars=1;
  R.Paid=Income(R.Day,R.Hour-2,N,1);R.Total+=R.Paid;A.Cash+=R.Paid;
  if(!A.Save(Path)||!B.Load(Path)||B.Freight.Trips!=N||B.Freight.Total!=R.Total||B.Cash!=A.Cash)return false;
 }
 FString Raw;
 if(!FFileHelper::LoadFileToString(Raw,*Path)||!Raw.StartsWith(TEXT("JA6,")))return false;
 if(!FFileHelper::SaveStringToFile(Raw+TEXT("7"),*Path)||B.Load(Path)||B.Freight.Trips!=2)return false;
 if(B.Resume(Path)!=FLife::EResume::Backup||B.Freight.Trips!=1)return false;
 for(auto Suffix:{TEXT(""),TEXT(".bak")})IFileManager::Get().Delete(*(Path+Suffix));
 UE_LOG(LogTemp,Display,TEXT("CANAL lift transactions=%d"),Cases);
 return Cases==432;
}

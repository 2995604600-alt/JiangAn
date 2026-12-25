#include "Breakfast.h"

FString FBreakfast::Begin(const FLife& L,bool Self)
{
 if(Active())return TEXT("已经在忙这一班。");
 FLife Preview=L;
 auto Why=Preview.VisitMarket(0,1);
 if(!Why.IsEmpty())return Why;
 if(Self&&L.Cash<24)return TEXT("自营需要留出 24 元食材钱，可以选帮厨。");
 *this=FBreakfast{};
 Day=L.Day;Hour=L.Hour;Own=Self;Step=ESoupStep::Wrap;
 return {};
}

bool FBreakfast::Pick(int Id)
{
 if(Id<0||Id>2||(Step!=ESoupStep::Wrap&&Step!=ESoupStep::Season))return false;
 if(Id!=(Step==ESoupStep::Wrap?Filling():Garnish())){
  Mistakes++;Clean=false;return false;
 }
 Step=Step==ESoupStep::Wrap?ESoupStep::Stove:ESoupStep::Serve;
 Started=false;Heat=Simmer=0;
 return true;
}

void FBreakfast::Cook(float Dt,bool Fire)
{
 if(Step!=ESoupStep::Stove)return;
 Started=Started||Fire;
 if(!Started)return;
 // Integrate in short intervals to keep the heat band consistent on slower GPUs.
 for(float Left=FMath::Clamp(Dt,0.f,.25f);Left>0;){
  float H=FMath::Min(Left,1.f/120);Left-=H;
  Heat=FMath::Clamp(Heat+H*(Fire?.58f:-.32f),0.f,1.f);
  if(Heat>=.97f){
   Heat=.30f;Clean=false;Mistakes++;Started=false;return;
  }
  if(Heat>=Low()&&Heat<=High())Simmer+=H;
  if(Simmer>=1.3f){Step=ESoupStep::Season;Heat=Simmer=0;Started=false;return;}
 }
}

bool FBreakfast::Serve(FLife& L)
{
 if(Step!=ESoupStep::Serve||Hour!=L.Hour||Day!=L.Day||Round>=3)return false;
 // No partial charge, relationship change or quest advance until the last bowl.
 if(Round<2){
  Perfect+=int(Clean);Round++;Clean=true;Step=ESoupStep::Wrap;
  return true;
 }
 FLife Next=L;
 if(Next.Cash<Cost()||!Next.VisitMarket(0,1).IsEmpty())return false;
 Perfect+=int(Clean);Round++;
 Next.Cash+=Net()-L.MarketOffer(0,1).Income;
 L=MoveTemp(Next);Step=ESoupStep::Idle;
 return true;
}

bool FBreakfast::Test()
{
 int Count=0;
 for(int Mode=0;Mode<2;Mode++)for(int Mask=0;Mask<8;Mask++)for(int DayNo=1;DayNo<=6;DayNo++)for(int Rate:{24,60,120}){
  FLife L;L.BookStep=1;L.Day=DayNo;L.Hour=12;
  FBreakfast B;
  if(!B.Begin(L,Mode!=0).IsEmpty()||B.Begin(L,true).IsEmpty()||B.Serve(L))return false;
  int Guests=0,Hits=0;
  for(int K=0;K<3;K++){
   if(Guests&(1<<B.Guest()))return false;
   Guests|=1<<B.Guest();
   if(Mask&(1<<K)){
    if(B.Pick((B.Filling()+1)%3)||B.Clean)return false;
   }else Hits++;
   if(!B.Pick(B.Filling())||B.Step!=ESoupStep::Stove)return false;
   if(Mask&(1<<K)){
    for(int J=0;J<8;J++)B.Cook(.23f,true);
    if(B.Mistakes<2||B.Step!=ESoupStep::Stove)return false;
   }
   for(int J=0;J<5*Rate&&B.Step==ESoupStep::Stove;J++)B.Cook(1.f/Rate,B.Heat<B.Low()+.12f);
   if(B.Step!=ESoupStep::Season||!B.Pick(B.Garnish())||!B.Serve(L)||B.Serve(L))return false;
   if(K<2&&(L.Cash!=60||L.Hour!=12||L.BookStep!=1||L.Energy!=90))return false;
  }
  if(B.Active()||B.Serve(L)||B.Perfect!=Hits||L.BookStep!=2||L.BookHelp!=1||L.Hour!=14||L.Food!=65||L.Energy!=77||
     L.Cash!=60+(Mode?21+14*Hits:38+4*Hits))return false;
  Count++;
 }
 FLife Poor;Poor.Cash=23;FBreakfast Trial;
 if(Trial.Begin(Poor,true).IsEmpty()||!Trial.Begin(Poor,false).IsEmpty())return false;
 Poor.Hour=13;FBreakfast Late;
 if(Late.Begin(Poor,false).IsEmpty())return false;
 FLife Pending;Pending.BookStep=1;
 FBreakfast Last;
 if(!Last.Begin(Pending,true).IsEmpty())return false;
 for(int K=0;K<3;K++){
  if(!Last.Pick(Last.Filling()))return false;
  for(int J=0;J<300&&Last.Step==ESoupStep::Stove;J++)Last.Cook(1.f/60,Last.Heat<Last.Low()+.15f);
  if(Last.Pick((Last.Garnish()+1)%3)||!Last.Pick(Last.Garnish()))return false;
  if(K<2&&!Last.Serve(Pending))return false;
 }
 if(Last.Round!=2||Last.Perfect!=0||Pending.Cash!=60||Pending.BookStep!=1)return false;
 Pending.Cash=23;
 if(Last.Serve(Pending)||Pending.Cash!=23||Last.Round!=2||Pending.BookHelp||Pending.Hour!=7)return false;
 Pending.Cash=24;Pending.Hour++;
 if(Last.Serve(Pending)||Pending.Cash!=24||Last.Round!=2||Pending.BookStep!=1)return false;
 Pending.Hour--;Pending.Energy=12;
 if(Last.Serve(Pending)||Pending.Energy!=12||Pending.Hour!=7||Pending.BookStep!=1)return false;
 Pending.Energy=13;
 if(!Last.Serve(Pending)||Pending.Cash!=45||Pending.Hour!=9||Pending.Energy!=0||Pending.BookStep!=2)return false;
 UE_LOG(LogTemp,Display,TEXT("CANAL breakfast transactions=%d"),Count);
 return Count==288;
}

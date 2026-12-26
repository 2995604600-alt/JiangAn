#include "TeaShift.h"

FString FTeaShift::Cross(FLife& L)
{
 if(L.Story!=18)return TEXT("旧渡口六章完成后复航。按 B 可提前试做。");
 if(L.Hour>19)return TEXT("末班船 19 点开，按 B 可免费试做。");
 if(L.Cash<6)return TEXT("往返票要 6 元。按 B 可免费试做。");
 L.Cash-=6;L.Hour++;
 return {};
}

FString FTeaShift::CanWork(const FLife& L,int Type)
{
 if(Type==0)return {};
 if(Type<1||Type>2||L.Story!=18)return TEXT("请乘船抵达茶坊后上工。");
 if(L.Hour>20)return TEXT("茶坊 22 点打烊，来不及开新炉了。");
 if(L.Energy<16||L.Food<10||L.Mood<10)return TEXT("需要体力 16、饱腹 10、心情 10，先回南桥休息。");
 if(Type==2&&L.Cash<(L.Day%3==0?38:28))return TEXT("鲜叶钱不够，可以选跟班。");
 return {};
}
FString FTeaShift::Begin(const FLife& L,int Type)
{
 if(Active())return TEXT("请先做完手头的茶。");
 FString Why=CanWork(L,Type);
 if(!Why.IsEmpty())return Why;
 *this=FTeaShift{};
 Day=L.Day;Hour=L.Hour;Mode=Type;Stage=ETeaStep::Select;
 Fee=Type==2?(Day%3==0?38:28):0;
 return {};
}
bool FTeaShift::Select(int Which)
{
 if(Stage!=ETeaStep::Select)return false;
 if(Which!=Variety()){Errors++;Clean=false;return false;}
 Stage=ETeaStep::Carry;
 return true;
}
bool FTeaShift::Fire()
{
 if(Stage!=ETeaStep::Carry)return false;
 Heat=0;Stage=ETeaStep::Roast;return true;
}
void FTeaShift::Tick(float Dt)
{
 if(Stage!=ETeaStep::Roast||Dt<=0)return;
 Heat+=Dt*Rate();
 if(Heat>Low()+18){
  Errors++;Clean=false;Heat=0;
 }
}
bool FTeaShift::Lift()
{
 if(Stage!=ETeaStep::Roast)return false;
 if(Heat<Low()){Clean=false;Errors++;return false;}
 Stage=ETeaStep::Pack;return true;
}
bool FTeaShift::Pack(FLife& L)
{
 if(Stage!=ETeaStep::Pack||Day!=L.Day||Hour!=L.Hour||!CanWork(L,Mode).IsEmpty())return false;
 Exact+=int(Clean);Clean=true;Heat=0;
 if(++Round<2){Stage=ETeaStep::Select;return true;}
 if(Mode){
  L.Hour+=2;L.Cash+=Net();L.Food-=10;L.Energy-=16;
  L.Mood=FMath::Min(100,L.Mood+5+2*Exact);
  if(Exact==2)L.Bond[2]=FMath::Min(5,L.Bond[2]+1);
 }
 Stage=ETeaStep::Idle;
 return true;
}

bool FTeaShift::Test()
{
 FLife L;
 if(Cross(L).IsEmpty()||L.Hour!=7||L.Cash!=60)return false;
 L.Story=18;L.Hour=20;
 if(Cross(L).IsEmpty())return false;
 L.Hour=19;L.Cash=5;
 if(Cross(L).IsEmpty()||L.Hour!=19)return false;
 L.Cash=6;
 if(!Cross(L).IsEmpty()||L.Hour!=20||L.Cash!=0||!CanWork(L,1).IsEmpty()||CanWork(L,2).IsEmpty())return false;
 int Cases=0;
 for(int T=0;T<3;T++)for(int D=1;D<=6;D++)for(int H=7;H<=20;H++)for(int M=0;M<16;M++){
  FLife Save;Save.Story=T?18:0;Save.Day=D;Save.Hour=H;
  FTeaShift S;
  if(!S.Begin(Save,T).IsEmpty()||S.Begin(Save,T).IsEmpty())return false;
  int Good=0;
  for(int K=0;K<2;K++){
   int Leaf=(D+H+K)%3;
   int Fault=(M>>(K*2))&3;
   if(S.Fire()||S.Pack(Save)||S.Lift())return false;
   if(Fault==1&&S.Select((Leaf+1)%3))return false;
   if(!S.Select(Leaf)||S.Select(Leaf)||!S.Fire()||S.Fire())return false;
   if(Fault==2&&S.Lift())return false;
   if(Fault==3){S.Tick(6.f);if(S.Heat!=0||S.Clean)return false;}
   S.Tick((47.f+15*Leaf)/(21.f+3*Leaf));
   if(!S.Lift()||S.Lift())return false;
   if(T){
    FLife Changed=Save;Changed.Energy=15;
    if(S.Pack(Changed)||Changed.Cash!=60||S.Round!=K)return false;
    Changed=Save;Changed.Story=17;
    if(S.Pack(Changed))return false;
    if(T==2){Changed=Save;Changed.Cash=S.Fee-1;if(S.Pack(Changed))return false;}
   }
   Good+=int(!Fault);
   if(!S.Pack(Save)||S.Pack(Save))return false;
   if(!K&&(Save.Cash!=60||Save.Hour!=H||Save.Energy!=90||Save.Food!=75))return false;
  }
  int Pay=T==2?63+20*Good-(D%3==0?10:0):T==1?68+5*Good:0;
  if(S.Active()||S.Errors!=2-Good||S.Exact!=Good||Save.Hour!=H+(T?2:0)||Save.Cash!=60+Pay||
     Save.Energy!=(T?74:90)||Save.Food!=(T?65:75)||Save.Mood!=(T?75+Good*2:70)||Save.Bond[2]!=int(T&&Good==2))return false;
  Cases++;
 }
 UE_LOG(LogTemp,Display,TEXT("CANAL Tea transactions=%d"),Cases);
 return Cases==4032;
}

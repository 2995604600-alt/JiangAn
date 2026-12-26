#include "TownStage.h"
#include "Camera/CameraActor.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"
#include "Misc/FileHelper.h"

bool ATownStage::ReadPortraits()
{
 TArray<uint8> Bytes;
 if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("Street/Portrait.jmf")))||Bytes.Num()<8)return false;
 FMemoryReader R(Bytes);
 uint32 Header,Count;R<<Header<<Count;
 if(Header!=0x31464d4a||Count!=2)return false;
 for(int I=0;I<2;I++){
  auto& Face=Portraits[I];int32 Id=0;
  if(R.TotalSize()-R.Tell()<8)return false;
  R<<Id<<Face.Expected;
  if(Id!=4+I||Face.Expected<3||Face.Expected>1000000)return false;
  for(auto& Group:Face.Shapes){
   if(R.TotalSize()-R.Tell()<4)return false;
   int32 N=0;R<<N;
   if(N<200||N>Face.Expected||R.TotalSize()-R.Tell()<16*N)return false;
   int Prev=-1;
   for(int J=0;J<N;J++){
    int32 Index;float X,Y,Z;R<<Index<<X<<Y<<Z;
    FVector D(Y,X,Z);
    if(Index<=Prev||Index>=Face.Expected||D.ContainsNaN()||D.Size()>3)return false;
    Group.Add({Index,D});Prev=Index;
   }
  }
 }
 return !R.IsError()&&R.Tell()==R.TotalSize();
}

void FQuayPortrait::Weld(TArray<FVector>& Points,TArray<FVector>& Normals,TArray<FLinearColor>& Colors,TArray<int32>& Indices)
{
 // Source stream is a triangle list. Retain material seams while indexing shared vertices.
 TMap<FVector,int32> Index;
 TArray<FLinearColor> Tint;
 for(int I=0;I<Points.Num();I++){
  int32* Id=Index.Find(Points[I]);
  if(Id&&Colors[I]==Tint[*Id])Indices[I]=*Id;
  else{
   Indices[I]=Rest.Add(Points[I]);N.Add(Normals[I]);Tint.Add(Colors[I]);
   Index.Add(Points[I],Indices[I]);
  }
 }
 for(auto& Target:Shapes){
  TBitArray<> Used(false,Rest.Num());
  int Write=0;
  for(auto D:Target){
   int I=Indices[D.Index];if(Used[I])continue;
   Used[I]=true;Target[Write++]={I,D.Delta};
  }
  Target.SetNum(Write);
 }
 Points=Rest;P=Rest;Normals=N;Colors=MoveTemp(Tint);
 UE_LOG(LogTemp,Display,TEXT("CANAL portrait welded %d to %d blink=%d speak=%d smile=%d"),Expected,P.Num(),Shapes[0].Num(),Shapes[1].Num(),Shapes[2].Num());
}
void FQuayPortrait::Pose(float Close,float Open,float Grin)
{
 if(!Surface||P.IsEmpty())return;
 if(FMath::Abs(Close-Blink)<.002f&&FMath::Abs(Open-Jaw)<.002f&&FMath::Abs(Grin-Smile)<.002f)return;
 Blink=Close;Jaw=Open;Smile=Grin;
 FMemory::Memcpy(P.GetData(),Rest.GetData(),Rest.Num()*sizeof(FVector));
 float Weights[]={Close,Open,Grin};
 for(int K=0;K<3;K++)if(Weights[K]>.001f)
  for(const auto& D:Shapes[K])P[D.Index]+=D.Delta*Weights[K];
 Surface->UpdateMeshSection(0,P,N,{},{},{});
}
void ATownStage::BeginInterview(int Id)
{
 if(Room!=11||Id<4||Id>5||Speaker>=0||Id!=EastFriend())return;
 Speaker=Id;Path.Reset();TalkClock=0;TalkAngle=Id==4?-21:28;
 Lines[0].Empty();Lines[1].Empty();Lines[2].Empty();Syllables.Reset();Times.Reset();SayLength=0;WordTime=0;
 Skin.Surface->SetVisibility(false);
 People[9-Id].Root->SetVisibility(false,true);
 auto& L=People[Id];L.Relax();
 L.Root->SetRelativeRotation(FRotator(0,180,0));
 Speak(false);
}
void ATownStage::Speak(bool Cheer)
{
 WordTime=0;AnswerMood=Cheer;
}
void ATownStage::EndInterview()
{
 if(Speaker<0)return;
 Portraits[Speaker-4].Pose(0,0,0);
 Skin.Surface->SetVisibility(true);
 People[9-Speaker].Root->SetVisibility(true,true);
 People[Speaker].Relax();Speaker=-1;EastTalk=0;
}
void ATownStage::Say(const FString& A,const FString& B,const FString& C)
{
 Lines[0]=A;Lines[1]=B;Lines[2]=C;
 Syllables.Reset();Times.Reset();
 float T=.18f;
 for(int L=0;L<3;L++){
  LineFirst[L]=Syllables.Num();LineChars[L]=Lines[L].Len();
  for(int I=0;I<Lines[L].Len();I++){
   TCHAR Ch=Lines[L][I];
   bool Pause=Ch==TEXT('，')||Ch==TEXT('。')||Ch==TEXT('！')||Ch==TEXT('？')||Ch==TEXT('、')||Ch==TEXT('；')||Ch==TEXT('：');
   float Open=Pause?0.f:.36f+.64f*FMath::Frac(FMath::Abs(FMath::Sin((I+1)*12.9898f+(L+1)*78.233f+FMath::Max(0,Speaker)*3.17f))*43758.5453f);
   Syllables.Add(Open);Times.Add(T);
   T+=Pause?.24f:.15f;
  }
  if(L<2&&!Lines[L+1].IsEmpty()){Syllables.Add(0.f);Times.Add(T);T+=.3f;}
 }
 SayLength=T+.4f;
 WordTime=0;
}
int32 ATownStage::Spoken(int Line) const
{
 if(Line<0||Line>2)return 0;
 int32 N=0;
 for(int I=0;I<LineChars[Line];I++){int K=LineFirst[Line]+I;if(K<Times.Num()&&Times[K]<=WordTime)N++;}
 return N;
}
float ATownStage::Mouth() const
{
 if(Syllables.Num()==0||WordTime>=SayLength)return 0;
 int K=0;while(K+1<Times.Num()&&Times[K+1]<=WordTime)K++;
 float Start=Times[K],Next=(K+1<Times.Num())?Times[K+1]:SayLength;
 if(WordTime<Start)return 0;
 float U=FMath::Clamp((WordTime-Start)/FMath::Max(.05f,Next-Start),0.f,1.f);
 float Prev=(K>0)?Syllables[K-1]:0.f;
 float Open=FMath::Lerp(Prev,Syllables[K],FMath::SmoothStep(0.f,.5f,U));
 return Open*(1-.5f*FMath::SmoothStep(.7f,1.f,U));
}
void ATownStage::InterviewPose(float Dt,float Turn)
{
 if(Speaker<0)return;
 TalkClock+=Dt;WordTime+=Dt;
 TalkAngle=FMath::Clamp(TalkAngle+Turn*Dt*65,-62.f,62.f);
 auto& L=People[Speaker];
 auto& Face=Portraits[Speaker-4];
 float Speaking=SayLength>0?1-FMath::SmoothStep(SayLength-.3f,SayLength,WordTime):0;
 float Jaw=.95f*Mouth();
 float Grin=FMath::FInterpTo(Face.Smile,AnswerMood?.94f:Speaker==4?.46f:.29f,Dt,5.8f);
 float Clock=FMath::Fmod(TalkClock,5.3f);
 auto Lid=[&](float At){return 1.f-FMath::SmoothStep(.018f,.129f,FMath::Abs(Clock-At));};
 Face.Pose(FMath::Max3(Lid(1.22f),Lid(4.41f),Lid(4.74f)),Jaw,Grin);
 float Beat=FMath::Sin(WordTime*6.27f);
 float Nod=Speaking*Beat*2.42f;
 L.Chest->SetRelativeLocationAndRotation(FVector(0,0,88+.38*FMath::Sin(Time*2.15f)),FRotator(.6f*Beat,1.73f*Beat,0));
 L.Head->SetRelativeRotation(FRotator(1+Nod,TalkAngle*.22f+3*FMath::Sin(TalkClock*2.11f),-1.8f*Beat));
 for(int Side=0;Side<2;Side++){
  float Gesture=Side==Speaker-4?Speaking*FMath::SmoothStep(0.f,.38f,WordTime):0;
  L.Arm[Side]->SetRelativeRotation(FRotator(9+Gesture*(21+9*Beat),0,(Side?-1:1)*13*Gesture));
  L.Elbow[Side]->SetRelativeRotation(FRotator(12+(61+17*Beat)*Gesture,0,0));
  L.Wrist[Side]->SetRelativeRotation(FRotator(-10+11*Beat*Gesture,0,0));
 }
 FRotator View(-2,TalkAngle,0);
 FVector Center=L.Root->GetRelativeTransform().TransformPosition(FVector(2,0,149));
 Center+=FRotator(0,TalkAngle+90,0).Vector()*22;
 Rig->SetActorLocationAndRotation(Center-View.Vector()*158,View);
}


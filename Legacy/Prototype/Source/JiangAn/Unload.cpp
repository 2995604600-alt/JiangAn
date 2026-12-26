#include "River.h"

bool FUnload::Test()
{
 FUnload U;
 if(U.Active||U.Mode||U.Moved||U.Held!=-1||U.Give!=1.f||U.Buyer!=9)return false;
 U.Add(2,88);
 if(!U.Active||U.Type!=2||U.Net!=88||U.Buyer!=7||U.Moved||U.Held!=-1||U.Count||U.Mode)return false;
 U.Add(0,57);U.Add(1,70);U.Add(2,60);
 if(U.Count!=2||U.Queue[0]!=0||U.Queue[1]!=1||U.QueueNet[0]!=57||U.QueueNet[1]!=70)return false;
 U.Mode=true;U.Moved=1;U.Held=-1;
 if(!U.Next()||U.Type!=0||U.Net!=57||U.Buyer!=9||U.Moved||U.Held!=-1||U.Count!=1||!U.Mode)return false;
 if(!U.Next()||U.Type!=1||U.Net!=70||U.Buyer!=6||U.Count||!U.Mode)return false;
 U.Held=1;
 if(U.Next()||U.Active||U.Mode||U.Moved||U.Held!=-1)return false;
 U.Add(5,10);U.Add(-1,10);
 if(U.Active||U.Count)return false;
 FUnload V;
 V.Add(1,70);V.Mode=true;V.Held=0;V.Defer();
 if(!V.Active||V.Mode||V.Held!=-1||V.Next()||V.Active)return false;
 return true;
}

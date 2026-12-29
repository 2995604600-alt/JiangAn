#include "PhotoStage.h"

void FPhotoStage::PhotoCamera(float Angle,float Scale)
{
    Yaw=FMath::Clamp(Angle,-MaxYaw,MaxYaw);
    Zoom=FMath::Clamp(Scale,MinZoom,MaxZoom);
}

FTransform FPhotoStage::Camera(const FVector& Center) const
{
    const FRotator Aim(-7,Yaw,0);
    return FTransform(Aim,Center-Aim.Vector()*(505.f/Zoom));
}

// A small three-dimensional set for each of the first three collectible subjects.
// All geometry is batched by mesh and palette through the street builder.
void FPhotoStage::Build(FStagePart Mesh)
{
    constexpr uint32 Wood=0x794330, Beam=0x462d2b, Jade=0x23615b, Cream=0xffdf9b;
    constexpr uint32 Red=0xcc4430, Navy=0x23394b, Brass=0xffab33;
    FPhotoStage Scene;
    for (int Theme=0;Theme<3;++Theme)
    {
        Scene.Backdrop=Theme;
        const FVector Base=Scene.Origin();
        const bool Tea=Theme==2, Yard=Theme==0;
        auto Part=[&](uint32 Color,FVector P,FVector Size,int Shape=0,FRotator Rot=FRotator::ZeroRotator)
        {
            Mesh(Shape,Color,Base+P,Size,Rot,nullptr);
        };
        auto Line=[&](uint32 Color,FVector A,FVector B,double Diameter)
        {
            Part(Color,(A+B)*.5,{Diameter,Diameter,(B-A).Size()},2,FRotationMatrix::MakeFromZ(B-A).Rotator());
        };
        // Planks and pier edge.
        for (int I=-27;I<=6;++I)
            Part(I%2?0xb0714e:0xa26143,{I*23.,0,-4},{22.5,1660,8});
        Part(Beam,{148,0,-10},{14,1100,24});
        Part(Theme==1?0xffab79:0x8fc5cd,{1420,0,320},{28,5400,1700});
        Part(Theme==1?0x417b89:0x326e7d,{870,0,-51},{1500,4400,14});
        if (!Yard)
            Part(Cream,{1270,-265,212},{200,200,6},2,FRotator(90,0,0));
        FRandomStream Rand(402+Theme);
        for (int I=-11;I<=11;++I)
        {
            const double Y=I*174.;
            Part(I%2?0x709698:0x618788,{1110,Y,-60},{380,610,Rand.FRandRange(360,645)},1);
            const double Z=Rand.FRandRange(45.,182.);
            Part(I%2?0x356071:0x466d78,{875,Y,Z/2-44},{156,170,Z});
            for (int J=-1;J<=1;++J)
            {
                Part(Cream,{794,Y+J*38,Z-77},{7,17,12});
                Part(0x96d1c8,{Rand.FRandRange(190,700),Y+Rand.FRandRange(-75,75),-42},{5,89,1});
            }
        }
        if (Yard)
        {
            // Portal crane, suspended hook, hull and striped funnel.
            Part(Navy,{595,148,-18},{153,640,86});
            Part(Red,{590,148,-32},{170,640,17});
            Part(Cream,{592,230,64},{108,171,89});
            for (int J=-2;J<=2;++J) Part(Navy,{536,230.+30*J,82},{4,21,21});
            Part(Red,{592,252,151},{53,53,95},2);
            Part(Beam,{592,252,190},{56,56,17},2);
            for (int Sign:{-1,1})
                Line(Red,{433,-230.+Sign*87,-44},{433,-230.+Sign*24,201},15);
            Part(Red,{433,-167,200},{38,470,25});
            Part(Brass,{433,-232,166},{67,96,64});
            Part(Navy,{398,-232,174},{5,75,29});
            Line(Red,{433,-232,247},{433,58,210},7);
            Line(Red,{433,-232,247},{433,-380,210},7);
            Line(Beam,{433,-112,194},{433,-112,103},5);
            Part(Brass,{433,-112,93},{21,21,27},2);
        }
        else if (!Tea)
        {
            // River span with paired pylons and a fan of stay cables.
            Part(Beam,{660,0,74},{92,2160,15});
            for (int Sign:{-1,1})
            {
                const double Y=Sign*370.;
                Part(Red,{666,Y,91},{45,21,274});
                for (int J=-5;J<=5;++J)
                    Line(Cream,{657,Y,222},{633,Y+J*67.,80},3);
            }
            Part(Wood,{414,195,-14},{78,247,55},1);
            Part(Cream,{414,195,26},{66,123,47});
            Part(Jade,{414,195,52},{76,144,10});
            Line(Beam,{414,172,53},{414,172,119},4);
            Part(Red,{414,196,106},{4,48,22});
        }
        if (Tea)
        {
            for (int D:{-1,1})
            {
                Part(Beam,{119,D*155.,130},{24,24,260},2);
                Part(Jade,{119,D*273.,127},{14,204,264});
                for (int J=0;J<6;++J)
                    Part(Wood,{109,D*(180.+26*J),138},{9,6,193});
                for (int J=0;J<8;++J)
                    Part(Wood,{109,D*247.,51.+24*J},{9,160,6});
                Line(Beam,{78,D*105.,261},{78,D*105.,182},3);
                Part(Red,{78,D*105.,163},{39,39,49},1);
                for (int K:{-1,1}) Part(Brass,{78,D*105.,163.+K*20},{25,25,6},2);
                Part(Red,{78,D*105.,130},{6,6,23},2);
            }
            Part(Beam,{103,0,252},{73,796,29});
            Part(Wood,{15,-118,64},{84,121,8});
            for (int D:{-1,1}) for (int J:{-1,1})
                Part(Beam,{15.+D*33,-118.+J*51,31},{8,8,62});
            Part(Jade,{14,-130,84},{37,37,32},1);
            Part(Brass,{14,-130,99},{20,20,4},2);
            Line(Jade,{14,-119,82},{14,-101,96},9);
            for (int I=0;I<2;++I)
                Part(Cream,{-7,-100.+I*26,74},{15,15,12},2);
        }
        for (int I=-4;I<=4;++I)
        {
            Part(Navy,{135,I*112.+56,33},{11,11,73});
            Part(Brass,{135,I*112.+56,70},{15,15,7},2);
        }
        for (double Z:{27.,58.}) Part(Beam,{135,0,Z},{7,1100,7});
        if (!Tea)
        {
            for (int I=0;I<2;++I)
            {
                const double Y=I==0?-158.:162.;
                Part(Wood,{35,Y,26},{55,63,52});
                for (int K:{-1,1}) Part(Beam,{35,Y+K*22,26},{58,7,55});
                Part(Jade,{37,Y,55},{45,46,9},2);
                Part(Brass,{37,Y,63},{19,19,15},2);
            }
        }
    }
}

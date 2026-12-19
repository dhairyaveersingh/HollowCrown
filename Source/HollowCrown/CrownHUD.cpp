#include "CrownGame.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Rendering/SlateResourceHandle.h"
#include "Fonts/FontCache.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include <initializer_list>

namespace
{
const FLinearColor Ink(.005f,.010f,.016f,.91f);
const FLinearColor Panel(.018f,.029f,.036f,.85f);
const FLinearColor Muted(.51f,.58f,.60f,1.f);
const FLinearColor White(.97f,.91f,.76f,1.f);
const FLinearColor Teal(.16f,.74f,.62f,1.f);
const FLinearColor Gold(.91f,.60f,.25f,1.f);
const FLinearColor Red(.95f,.20f,.16f,1.f);
const FLinearColor BronzeLine(.43f,.29f,.13f,.75f);
const FLinearColor DullLine(.20f,.26f,.27f,.60f);

bool Inside(FVector2D P,float X,float Y,float W,float H)
{ return P.X>=X&&P.X<=X+W&&P.Y>=Y&&P.Y<=Y+H; }

struct FPainter
{
    const FGeometry& G;
    FSlateWindowElementList& Out;
    int32 Layer;
    float S;
    FVector2D Cursor;
    float Time;
    FPaintGeometry Rect(float X,float Y,float W,float H) const
    {
        return G.ToPaintGeometry(FVector2D(W*S,H*S),FSlateLayoutTransform(FVector2D(X*S,Y*S)));
    }
    void Box(float X,float Y,float W,float H,FLinearColor C) const
    {
        if(W<=0 || H<=0) return;
        FSlateDrawElement::MakeBox(Out,Layer,Rect(X,Y,W,H),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,C);
    }
    // Slate's orientation describes the colour stops, perpendicular to the blend direction.
    void Fade(float X,float Y,float W,float H,FLinearColor A,FLinearColor B,bool Across=true) const
    {
        if(W<=0 || H<=0) return;
        FSlateDrawElement::MakeGradient(Out,Layer,Rect(X,Y,W,H),
            {FSlateGradientStop(FVector2f::ZeroVector,A),FSlateGradientStop(FVector2f(W*S,H*S),B)},
            Across?Orient_Vertical:Orient_Horizontal);
    }
    void Text(float X,float Y,const FString& T,int32 Size,FLinearColor C=White,bool Bold=false,
        int32 Tracking=0,float Anchor=0.f) const
    {
        if(T.IsEmpty()) return;
        FSlateFontInfo Font=FCoreStyle::GetDefaultFontStyle(Bold?"Bold":"Regular",Size*S);
        Font.LetterSpacing=Tracking;
        if(Tracking||Anchor!=0.f)
        {
            // Direct MakeText bypasses letter spacing. Shape once at the true screen DPI
            // so centering, tracking and right-aligned key prompts use identical advances.
            const float DPI=G.GetAccumulatedLayoutTransform().GetScale();
            const auto Cache=FSlateApplication::Get().GetRenderer()->GetFontCache();
            const auto Run=Cache->ShapeUnidirectionalText(T,Font,DPI,TextBiDi::ETextDirection::LeftToRight,
                ETextShapingMethod::KerningOnly);
            X-=Anchor*Run->GetMeasuredWidth()/(S*DPI);
            FSlateDrawElement::MakeShapedText(Out,Layer+1,Rect(X,Y,1200,100),Run,ESlateDrawEffect::None,C,FLinearColor::Transparent);
            return;
        }
        FSlateDrawElement::MakeText(Out,Layer+1,Rect(X,Y,1200,100),T,Font,ESlateDrawEffect::None,C);
    }
    void Center(float X,float Y,const FString& Label,int32 Size,FLinearColor Color=White,int32 Tracking=0,bool Bold=false) const
    {
        Text(X,Y,Label,Size,Color,Bold,Tracking,.5f);
    }
    void Stroke(TArray<FVector2f> Vertices,FLinearColor Color,float Thickness) const
    {
        const float Scale=S*G.GetAccumulatedLayoutTransform().GetScale();
        FSlateDrawElement::MakeLines(Out,Layer+1,G.ToPaintGeometry(),MoveTemp(Vertices),ESlateDrawEffect::None,
            Color,true,FMath::Max(.65f,Thickness*Scale));
    }
    void Lines(std::initializer_list<FVector2D> Points,FLinearColor Color,float Thickness=1.f) const
    {
        TArray<FVector2f> Vertices;
        Vertices.Reserve(static_cast<int32>(Points.size()));
        for (const FVector2D& Point : Points) Vertices.Add(FVector2f(Point)*S);
        Stroke(MoveTemp(Vertices),Color,Thickness);
    }
    void Gem(float X,float Y,float Size,FLinearColor C) const
    {
        Lines({{X,Y-Size},{X+Size,Y},{X,Y+Size},{X-Size,Y},{X,Y-Size}},C,1.15f);
        if(Size>=5) Box(X-1.5f,Y-1.5f,3,3,C);
    }
    void Rule(float X,float Y,float HalfWidth,FLinearColor C=BronzeLine) const
    {
        const FLinearColor End=C.CopyWithNewOpacity(0.f);
        Fade(X-HalfWidth,Y,HalfWidth-10,1,End,C);
        Fade(X+10,Y,HalfWidth-10,1,C,End);
        Gem(X,Y,4,C);
    }
    void Plate(float X,float Y,float W,float H,FLinearColor Fill=Ink,FLinearColor Edge=BronzeLine) const
    {
        Fade(X,Y,W,H,Fill,Fill.CopyWithNewOpacity(.88f*Fill.A),false);
        Box(X,Y,W,1,Edge);
        Box(X,Y+H-1,W,1,Edge);
        Box(X,Y,1,H,Edge*.5f);
        Box(X+W-1,Y,1,H,Edge*.5f);
    }
    void Crest(float X,float Y,float Size) const
    {
        const auto V=[=](float U,float W) { return FVector2D(X+U*Size,Y+W*Size); };
        const float T=Size>60.f?1.9f:1.45f;
        for(float Side:{-1.f,1.f})
        {
            const auto A=[&](float U,float W){ return V(.5f+U*Side,W); };
            Lines({A(0,.05f),A(.15f,.55f),A(.43f,.29f),A(.30f,.77f),A(0,.89f)},Gold,T);
            Lines({A(0,.78f),A(.246f,.68f),A(.29f,.56f)},Gold,T);
            if(Size>60.f)
            {
                Lines({A(.10f,.33f),A(.23f,.15f),A(.22f,.39f)},Gold,T);
                Lines({A(.08f,.51f),A(0,.69f),A(0,.34f)},Gold,1.2f);
                Lines({A(.29f,.84f),A(0,.96f)},BronzeLine,1.4f);
            }
        }
    }
    void Button(float X,float Y,float W,const FString& Key,const FString& Label,const FString& Detail,
        bool Enabled=true,bool Accent=false) const
    {
        const bool Hover=Enabled&&Inside(Cursor,X,Y,W,66);
        const FLinearColor Edge=Hover?White:Accent&&Enabled?Gold:Enabled?BronzeLine:DullLine;
        const FLinearColor Fill=Hover?FLinearColor(.11f,.09f,.054f,.96f):
            Enabled&&Accent?FLinearColor(.046f,.092f,.088f,.95f):Panel;
        Plate(X,Y,W,66,Fill,Edge);
        const float Margin=W<145?10:15;
        if(Accent||Hover) Gem(X,Y+33,4,Edge);
        if(!Key.IsEmpty())
            Text(X+W-Margin,Y+13,Key,10,Enabled?Gold:Muted,true,45,1.f);
        Text(X+Margin,Y+8,Label,W<145?14:16,Enabled?White:Muted,true);
        Text(X+Margin,Y+37,Detail,W<145?10:11,Enabled?Muted:Muted*.83f);
    }
    void Bar(float X,float Y,float W,float H,float Fraction,FLinearColor C) const
    {
        const float Length=W*FMath::Clamp(Fraction,0.f,1.f);
        Box(X-1,Y-1,W+2,H+2,Ink);
        Box(X,Y,W,H,FLinearColor(.057f,.068f,.078f,.95f));
        Fade(X,Y,Length,H,C*.67f,C);
        if(Length>=2.f) Box(X+Length-2,Y,2,H,White);
    }
    void Veil(float H) const
    {
        const FLinearColor Shadow(.002f,.005f,.010f,.96f);
        const FLinearColor Mid=Shadow.CopyWithNewOpacity(.79f);
        Fade(0,0,457,H,Shadow,Mid);
        Fade(457,0,421,H,Mid,Shadow.CopyWithNewOpacity(0.f));
        Fade(0,H*.72f,1440,H*.28f,Ink.CopyWithNewOpacity(0.f),Ink.CopyWithNewOpacity(.63f),false);
    }
    void Action(float H,const FString& Key,const FString& Title) const
    {
        const bool Hover=Inside(Cursor,56,H-127,480,66);
        const float Y=H-94;
        const FLinearColor Edge=Hover?White:Gold;
        const FLinearColor Core(.42f,.23f,.087f,Hover?.65f:.26f+.075f*FMath::Sin(Time*2.1f));
        const FLinearColor End=Core.CopyWithNewOpacity(0);
        Fade(56,Y-32,240,64,End,Core);
        Fade(296,Y-32,240,64,Core,End);
        for(float Sign:{-1.f,1.f})
        {
            Fade(56,Y+Sign*32,240,1,End,Edge);
            Fade(296,Y+Sign*32,240,1,Edge,End);
            const float X=296+Sign*(217+(Hover?6:0));
            Gem(X,Y,5,Edge);
            Lines({{X-Sign*15,Y-8},{X-Sign*7,Y},{X-Sign*15,Y+8}},Edge);
        }
        Center(296,Y-23,Title,16,White,115);
        Center(296,Y+6,Key,10,Gold,210,true);
    }
};

// The two-line inscription is drawn in one Slate batch. Each stroke has a
// one-pixel feather on its long edges, including the tapered bowls.
void Inscription(const FPainter& P,float X,float Y,float Width)
{
    TArray<FSlateVertex> Vertices;
    TArray<SlateIndex> Indices;
    Vertices.Reserve(2048);
    Indices.Reserve(8192);
    const float Pixel=1.f/(P.S*P.G.GetAccumulatedLayoutTransform().GetScale());
    float Left=X,Top=Y,Scale=Width/599.f;
    bool Brass=false;
    const auto Section=[&](FVector2f A,FVector2f B,bool Connect)
    {
        const auto Vertex=[&](FVector2f V,float Alpha)
        {
            const float T=FMath::Clamp(V.Y/100.f,0.f,1.f);
            FLinearColor Tint=Brass
                ?FMath::Lerp(FLinearColor(1.f,.81f,.45f),FLinearColor(.57f,.294f,.086f),T)
                :FMath::Lerp(FLinearColor(1.f,.98f,.89f),FLinearColor(.68f,.59f,.44f),T);
            Tint.A=Alpha;
            Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
                P.G.GetAccumulatedRenderTransform(),(FVector2f(Left,Top)+V*Scale)*P.S,
                FVector2f(.5f,.5f),Tint.ToFColor(true)));
        };
        const FVector2f Edge=(B-A).GetSafeNormal()*(Pixel*.54f/Scale);
        const SlateIndex Start=SlateIndex(Vertices.Num());
        Vertex(A-Edge,0); Vertex(A+Edge,1); Vertex(B-Edge,1); Vertex(B+Edge,0);
        if(Connect) for(SlateIndex I=Start; I<Start+3; ++I)
        {
            Indices.Add(I-4); Indices.Add(I); Indices.Add(I+1);
            Indices.Add(I-4); Indices.Add(I+1); Indices.Add(I-3);
        }
    };
    const auto Stem=[&](float X1,float Y1,float X2,float Y2,float Weight)
    {
        const FVector2f A(X1,Y1),B(X2,Y2);
        const FVector2f Offset=FVector2f(Y1-Y2,X2-X1).GetSafeNormal()*(Weight*.5f);
        Section(A-Offset,A+Offset,false);
        Section(B-Offset,B+Offset,true);
    };
    const auto Serif=[&](float At,float Base)
    {
        const float Tip=Base==0?5.f:-5.f;
        Section({At-13,Base},{At+13,Base},false);
        Section({At-4,Base+Tip},{At+4,Base+Tip},true);
        Stem(At-13,Base,At+13,Base,2);
    };
    const auto Post=[&](float At,float Weight=10.f)
    {
        Stem(At,0,At,100,Weight);
        Serif(At,0); Serif(At,100);
    };
    const auto Bowl=[&](float CX,float CY,float RX,float RY,float Begin,float End)
    {
        constexpr int32 Steps=64;
        for(int32 Step=0; Step<=Steps; ++Step)
        {
            const float A=FMath::Lerp(Begin,End,float(Step)/Steps);
            const float Cos=FMath::Cos(A),Sin=FMath::Sin(A);
            const FVector2f Outside(CX+RX*Cos,CY+RY*Sin);
            const FVector2f InsidePoint(CX+(RX-10.f)*Cos-Sin*2.f,CY+(RY-3.5f)*Sin);
            Section(Outside,InsidePoint,Step>0);
        }
    };
    const auto O=[&](){ Bowl(44,50,44,51,0,2.f*PI); };
    const auto W=[&]()
    {
        Stem(9,1,41,101,10); Stem(41,101,57,35,3.5f);
        Stem(46,1,75,101,10); Stem(75,101,105,0,3.5f);
        for(float At:{9.f,46.f,105.f}) Serif(At,0);
    };

    Post(13); Post(73); Stem(13,49,73,49,3.5f);
    Left+=103*Scale; O();
    for(int32 I=0;I<2;++I)
    {
        Left+=(I==0?105:87)*Scale;
        Post(13); Stem(13,98,65,98,4); Stem(64,99,70,80,3.5f);
    }
    Left+=87*Scale; O();
    Left+=105*Scale; W();

    Top+=120*Scale; Left=X; Scale=Width/523.f; Brass=true;
    Bowl(47,50,46,51,.68f,2.f*PI-.68f);
    Stem(83,18,83,33,3.5f); Stem(83,82,86,68,3.5f);
    Left+=103*Scale;
    Post(13); Bowl(35,26,36,26,-PI*.5f,PI*.5f);
    Stem(13,1.7f,36,1.7f,3.5f); Stem(13,50,36,50,3.5f);
    Stem(38,51,75,98,10); Stem(71,98,86,100,4);
    Left+=100*Scale; O();
    Left+=103*Scale; W();
    Left+=127*Scale; Post(13,3.5f); Post(77,3.5f);
    Stem(14,3,76,97,10);
    FSlateDrawElement::MakeCustomVerts(P.Out,P.Layer+1,FSlateResourceHandle(),Vertices,Indices,nullptr,0,0);
}

void DrawFrontEnd(FPainter& P,const ACrownGameMode& Game,float H)
{
    P.Veil(H);
    P.Layer+=2;
    const bool Paused=Game.bPaused;
    const bool End=Game.Phase==ECrownPhase::Victory||Game.Phase==ECrownPhase::Defeat;
    const bool Won=Game.Phase==ECrownPhase::Victory;
    constexpr float CX=296.f;
    const float Height=FMath::Min(855.f,H);
    const float Top=(H-Height)*.35f;
    const float MarkSize=FMath::Min(480.f,Height*(Paused?.46f:.595f));
    const float LogoY=Top+Height*.222f;
    const float Crown=Height*.098f;
    const float HaloY=LogoY-Crown*.82f;
    // The crest is a broken sun, repeated in the class and gate seals.
    for(int32 Ray=0; Ray<=32; ++Ray)
    {
        const float Angle=(Ray/32.f-1.f)*PI;
        const FVector2D Radial(FMath::Cos(Angle),FMath::Sin(Angle));
        const FVector2D Start(CX,HaloY+Crown*.13f);
        P.Lines({Start+Radial*Crown*.65f,Start+Radial*Crown*(Ray%4?.71f:.82f)},BronzeLine);
    }
    P.Crest(CX-Crown*.5f,HaloY-Crown*.5f,Crown);
    const float Pulse=.65f+.3f*FMath::Sin(P.Time*1.7f);
    P.Gem(CX,HaloY+2.f,4,White.CopyWithNewOpacity(Pulse));
    Inscription(P,CX-MarkSize*.5f,LogoY,MarkSize);
    const float CaptionY=LogoY+MarkSize*.39f+.039f*Height;
    P.Center(CX,CaptionY,Paused?TEXT("EXPEDITION PAUSED"):End?
        (Won?TEXT("THE SANCTUARY HELD"):TEXT("THE FRONTIER FELL")):TEXT("THE LAST SANCTUARY"),
        13,Paused||(End&&!Won)?White:Gold,280);
    P.Rule(CX,CaptionY+36,210);
    const float Body=CaptionY+Height*.068f;
    if(Paused)
    {
        const bool Dungeon=Game.Phase==ECrownPhase::Dungeon;
        const TCHAR* Keys[]={TEXT("WASD"),TEXT("Mouse"),TEXT("Hold LMB"),TEXT("Space / RMB"),TEXT("Hold Q"),TEXT("F"),Dungeon?TEXT("E"):TEXT("Arrows"),TEXT("R")};
        const TCHAR* Actions[]={TEXT("Move"),Dungeon?TEXT("Turn camera"):TEXT("Aim"),TEXT("Sword combo"),TEXT("Dodge"),TEXT("Charge Cinder Nova"),TEXT("Heal"),Dungeon?TEXT("Enter portal"):TEXT("Pan camera"),TEXT("Restart expedition")};
        for(int32 I=0;I<8;++I)
        {
            const float X=I%2==0?66.f:310.f;
            const float Y=Body+(I/2)*Height*.071f;
            P.Text(X,Y,Keys[I],11,Gold,true,40);
            P.Text(X,Y+17,Actions[I],13,White);
        }
        P.Action(H,TEXT("ESC"),TEXT("RESUME"));
    }
    else if(End)
    {
        const TCHAR* Labels[]={TEXT("GATE"),TEXT("ASSAULT"),TEXT("FALLEN")};
        const FString Values[]={FString::Printf(TEXT("%d%%"),FMath::CeilToInt(Game.GateHealth->Current)),
            FString::Printf(TEXT("%d / 3"),Game.Wave),FString::FromInt(Game.Casualties)};
        for (int32 I=0;I<3;++I)
        {
            const float X=CX+(I-1)*145.f;
            P.Center(X,Body,Labels[I],10,Muted,130,true);
            P.Center(X,Body+22,Values[I],21,I==2&&Game.Casualties>0?Red:White);
        }
        P.Action(H,TEXT("R"),TEXT("RAISE A NEW COMPANY"));
    }
    else
    {
        P.Center(CX,Body,TEXT("You won this siege once. Now you wake inside it."),14,White);
        P.Center(CX,Body+29,TEXT("Descend with two allies. Bring back the embers."),14,Muted);
        P.Center(CX,Body+58,TEXT("Hold the gates for three assaults."),14,Muted);
        P.Action(H,TEXT("SPACE"),TEXT("MUSTER YOUR COMPANY"));
    }
}

struct FPartyLayout
{
    static constexpr float Left=56.f;
    static constexpr float CardWidth=232.f;
    static constexpr float CardGap=16.f;
    static constexpr float ButtonWidth=480.f;
    float Height;
    float SlotTop() const { return FMath::Min(186.f,Height*.24f); }
    float RoleTop() const { return FMath::Min(318.f,Height*.44f); }
    float RoleSpacing() const { return Height<635.f?70.f:82.f; }
    float CardX(int32 Column) const { return Left+Column*(CardWidth+CardGap); }
    float RoleY(int32 Row) const { return RoleTop()+Row*RoleSpacing(); }
    float LaunchY() const { return Height-127.f; }
};

const FLinearColor Glass(.003f,.009f,.013f,.61f);
const FLinearColor HudQuiet(0.68f,0.75f,0.75f,1.f);

void CornerText(const FPainter& Paint, float X, float Y, const FString& Text, int32 Size,
    FLinearColor Color = White, bool bBold = false)
{
    Paint.Text(X+1.f,Y+1.f,Text,Size,FLinearColor(0.f,0.f,0.f,.9f),bBold);
    Paint.Text(X,Y,Text,Size,Color,bBold);
}

void DrawPartyHealth(const FPainter& Paint, float X, float Y, float Width, const FString& Name,
    const UCrownHealth* Health, bool bFallen = false)
{
    const float Current = Health && !bFallen ? Health->Current : 0.f;
    const float Maximum = Health ? Health->Maximum : 0.f;
    const float Fraction = Maximum > 0.f ? Current / Maximum : 0.f;
    const FString HP = bFallen ? FString(TEXT("0 HP"))
        : FString::Printf(TEXT("%d / %d HP"),FMath::CeilToInt(Current),FMath::CeilToInt(Maximum));
    CornerText(Paint,X,Y,Name,13,bFallen?Red:White,true);
    CornerText(Paint,X+Width-82.f,Y+1.f,HP,11,Fraction<.3f?Red:White);
    Paint.Bar(X,Y+20.f,Width,4.f,Fraction,Fraction<.3f?Red:Teal);
}

FString CooldownLabel(float Seconds, const TCHAR* Ready = TEXT("Ready"))
{
    return Seconds > 0.f ? FString::Printf(TEXT("%.1fs"),FMath::CeilToFloat(Seconds*10.f)/10.f) : FString(Ready);
}

const TCHAR* CompanionSkill(ERecruitClass Class)
{
    switch (Class)
    {
        case ERecruitClass::Archer: return TEXT("Quick Shot");
        case ERecruitClass::Mage: return TEXT("Arcane Burst");
        case ERecruitClass::Fighter: return TEXT("Sword Strike");
        case ERecruitClass::Tank: return TEXT("Shield Strike");
        case ERecruitClass::Cannon: return TEXT("Cannon Shot");
    }
    return TEXT("Attack");
}

void DrawDungeonHUD(const FPainter& Paint, const ACrownGameMode& Game, float Height)
{
    const ACrownHero* Hero = Game.Hero.Get();
    if (!IsValid(Hero)) return;

    constexpr float X = 24.f;
    constexpr float Width = 250.f;
    constexpr float HeroHeight = 78.f;
    constexpr float CompanionHeight = 51.f;
    const float PanelHeight = HeroHeight + CompanionHeight * Game.DungeonParty.Num();
    const float Top = Height - PanelHeight - 22.f;
    Paint.Fade(0,Top-8.f,Width+112.f,PanelHeight+30.f,Glass,Glass.CopyWithNewOpacity(0.f));
    Paint.Fade(X,Top-8.f,Width+24.f,1.f,Gold,BronzeLine.CopyWithNewOpacity(0.f));
    Paint.Gem(X,Top-8.f,5.f,Gold);
    const float Left = X+12.f;
    const float HeroY = Top+8.f;
    DrawPartyHealth(Paint,Left,HeroY,Width,TEXT("Warden"),Hero->Health);
    Paint.Bar(Left,HeroY+27,Width,2.f,Hero->Stamina/100.f,Gold);

    const FString Dodge = CooldownLabel(Hero->DodgeCooldown,Hero->Stamina>=28.f?TEXT("Ready"):TEXT("Too low"));
    const FString Nova = Hero->bCharging
        ? FString::Printf(TEXT("%d%%"),FMath::Clamp(FMath::RoundToInt(Hero->SpellCharge/1.2f*100.f),0,100))
        : CooldownLabel(Hero->NovaCooldown,Hero->Stamina>=45.f?TEXT("Ready"):TEXT("Too low"));
    const FString Flask = Hero->HealCooldown>0.f ? CooldownLabel(Hero->HealCooldown)
        : FString::Printf(TEXT("%d left"),Hero->HealCharges);
    CornerText(Paint,Left,HeroY+35.f,TEXT("Dodge [RMB]"),10,HudQuiet);
    CornerText(Paint,Left+85.f,HeroY+35.f,TEXT("Nova [Q]"),10,HudQuiet);
    CornerText(Paint,Left+174.f,HeroY+35.f,TEXT("Dawnsap [F]"),10,HudQuiet);
    CornerText(Paint,Left,HeroY+51.f,Dodge,11,Hero->DodgeCooldown>0.f||Hero->Stamina<28.f?Gold:White,true);
    CornerText(Paint,Left+85.f,HeroY+51.f,Nova,11,Hero->NovaCooldown>0.f||Hero->bCharging||Hero->Stamina<45.f?Gold:White,true);
    CornerText(Paint,Left+174.f,HeroY+51.f,Flask,11,Hero->HealCooldown>0.f?Gold:White,true);

    for (int32 Index=0; Index<Game.DungeonParty.Num(); ++Index)
    {
        const ACrownDefender* Companion = Game.DungeonParty[Index].Get();
        const bool bFallen = !IsValid(Companion) || Companion->bDead;
        const float RowY = Top + HeroHeight + Index * CompanionHeight + 4.f;
        // The expedition recruits occupy the first roster slots, even after their actors are destroyed.
        const int32 RecruitID = IsValid(Companion) ? Companion->RecruitID : Index;
        const FString Name = Game.Recruits.IsValidIndex(RecruitID)
            ? Game.Recruits[RecruitID].Name : TEXT("Companion");
        DrawPartyHealth(Paint,Left,RowY,Width,Name,IsValid(Companion)?Companion->Health.Get():nullptr,bFallen);
        if (bFallen)
        {
            CornerText(Paint,Left,RowY+29.f,TEXT("Fallen"),11,Red);
            continue;
        }
        CornerText(Paint,Left,RowY+29.f,CompanionSkill(Companion->Class),11,HudQuiet);
        CornerText(Paint,Left+Width-82.f,RowY+29.f,CooldownLabel(Companion->Cooldown),11,
            Companion->Cooldown>0.f?Gold:White);
    }

    // Keep encounter and portal prompts clear of the centre of the fight.
    const ACrownMonster* Boss = Game.DungeonBoss.Get();
    if (Game.bWerewolfCleared)
    {
        const bool bNearExit = FVector::DistSquared2D(Hero->GetActorLocation(),Game.Exit) < FMath::Square(210.f);
        Paint.Plate(1166.f,22.f,250.f,32.f,Glass);
        CornerText(Paint,1178.f,29.f,bNearExit?TEXT("E  Return to the sanctuary"):TEXT("Return to the northern portal"),12,Gold,true);
    }
    else if (IsValid(Boss)&&!Boss->bResolved&&Hero->GetActorLocation().Y>1600.f)
    {
        Paint.Plate(1166.f,22.f,250.f,42.f,Glass,Red);
        CornerText(Paint,1178.f,28.f,Boss->bEnraged?TEXT("Pale Regent  /  Unbound"):TEXT("Pale Regent"),12,White,true);
        Paint.Bar(1178.f,49.f,226.f,4.f,Boss->Health->Current/FMath::Max(Boss->Health->Maximum,1.f),Red);
    }
}
}

int32 UCrownHUD::NativePaint(const FPaintArgs& Args,const FGeometry& G,const FSlateRect& Culling,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool Enabled) const
{
    Super::NativePaint(Args,G,Culling,Out,Layer,Style,Enabled);
    auto* B=Cast<ACrownGameMode>(UGameplayStatics::GetGameMode(this));auto* PC=GetOwningPlayer();if(!B||!PC)return Layer;
    if(G.GetLocalSize().X<=0 || G.GetLocalSize().Y<=0) return Layer;
    const float S=G.GetLocalSize().X/1440,H=G.GetLocalSize().Y/S;
    int32 VW,VH;PC->GetViewportSize(VW,VH);float Scale=1440.f/FMath::Max(VW,1);
    float MouseX=0,MouseY=0;
    const FVector2D Cursor=PC->GetMousePosition(MouseX,MouseY)?FVector2D(MouseX*Scale,MouseY*Scale):FVector2D(-1,-1);
    FPainter P{G,Out,Layer+1,S,Cursor,float(UGameplayStatics::GetRealTimeSeconds(this))};
    auto Project=[&](FVector Pos) {
        FVector2D At;
        return PC->ProjectWorldLocationToScreen(Pos,At) ? At*Scale : FVector2D(-10000.f,-10000.f);
    };
    const bool Dungeon=B->Phase==ECrownPhase::Dungeon,Prep=B->Phase==ECrownPhase::Preparation,Wave=B->Phase==ECrownPhase::Wave;
    const bool End=B->Phase==ECrownPhase::Victory||B->Phase==ECrownPhase::Defeat;
    if(B->Phase==ECrownPhase::Menu||B->bPaused||End)
    {
        DrawFrontEnd(P,*B,H);
        return P.Layer+3;
    }
    if(B->Phase==ECrownPhase::PartySelection)
    {
        const FPartyLayout Layout{H};
        P.Veil(H);
        P.Layer+=2;
        const float Heading=FMath::Min(80.f,H*.065f);
        P.Text(56,Heading,TEXT("THE SUNKEN CHOIR"),11,Gold,true,185);
        P.Text(54,Heading+24,TEXT("Muster the company"),29,White);
        P.Text(56,Heading+80,TEXT("Choose two companions to join your Warden."),14,Muted);
        for(int32 I=0; I<2; ++I)
        {
            const float X=Layout.CardX(I);
            const bool Selected=B->SelectedPartySlot==I;
            const bool Hover=Inside(P.Cursor,X,Layout.SlotTop(),FPartyLayout::CardWidth,66);
            const auto Edge=Hover?White:Selected?Gold:DullLine;
            P.Plate(X,Layout.SlotTop(),FPartyLayout::CardWidth,66,Selected?FLinearColor(.08f,.061f,.035f,.91f):Panel,Edge);
            P.Text(X+14,Layout.SlotTop()+8,FString::Printf(TEXT("COMPANION  %s"),I==0?TEXT("I"):TEXT("II")),10,Selected?Gold:Muted,true,90);
            const FString Choice=B->PartyChoices.IsValidIndex(I)?ACrownGameMode::ClassName(B->PartyChoices[I]):TEXT("Unassigned");
            P.Text(X+14,Layout.SlotTop()+26,Choice,19,White);
            P.Gem(X+208,Layout.SlotTop()+33,Selected?8:4,Edge);
        }
        if(Layout.RoleTop()-Layout.SlotTop()>105)
        {
            P.Text(56,Layout.RoleTop()-33,B->SelectedPartySlot==0?TEXT("ASSIGN TO SLOT I"):TEXT("ASSIGN TO SLOT II"),10,Gold,true,130);
            P.Text(536,Layout.RoleTop()-33,TEXT("TAB    Change slot"),11,Muted,false,0,1.f);
        }
        const TCHAR* Roles[]={TEXT("Fast single shots"),TEXT("Arcane area damage"),TEXT("Aggressive close combat"),TEXT("Blocks three enemies")};
        for(int32 I=0; I<4; ++I)
        {
            const auto Role=ERecruitClass(I);
            const bool Selected=B->PortraitRole==I;
            P.Button(Layout.CardX(I%2),Layout.RoleY(I/2),FPartyLayout::CardWidth,
                FString::FromInt(I+1),ACrownGameMode::ClassName(Role),Roles[I],true,Selected);
        }
        const float Info=Layout.RoleY(1)+99;
        if(H>=780)
        {
            P.Text(56,Info,TEXT("Survivors join the garrison. The fallen stay behind."),13,White);
            P.Text(56,Info+56,TEXT("WASD   Move       Mouse   Orbit       Hold LMB   Strike"),12,Gold);
            P.Text(56,Info+81,TEXT("Space   Dodge       Hold Q   Nova        F   Heal       ESC   Pause"),12,Muted);
        }
        P.Action(H,TEXT("SPACE"),TEXT("ENTER THE SUNKEN CHOIR"));
        return P.Layer+3;
    }
    if(B->bOverworld)
    {
        P.Fade(0,0,1440,145,Ink,Ink.CopyWithNewOpacity(0.f),false);
        P.Crest(42,36,35);
        P.Text(94,29,TEXT("The Last Sanctuary"),22,White);
        P.Text(95,68,TEXT("O  /  ESC     Return to the causeway"),12,Gold);
        return P.Layer+2;
    }
    if(B->bTavernOpen)
    {
        P.Fade(0,0,1440,155,Ink,Ink.CopyWithNewOpacity(0.f),false);
        P.Crest(39,31,38);
        P.Text(93,22,TEXT("The Last Lantern"),24,White);
        P.Text(94,62,TEXT("SANCTUARY TAVERN"),10,Gold,true,150);
        P.Text(1210,39,FString::Printf(TEXT("%d  EMBERS"),B->Crystals),14,Gold,true,90,1.f);
        P.Text(1281,41,TEXT("T  /  ESC   Back"),12,Inside(P.Cursor,1250,0,190,88)?White:Muted,true);
        for(int32 I=0;I<B->TavernVisitors.Num();I++)
        {
            auto At=Project(B->TavernVisitors[I]+FVector(0,0,-130));
            At.X=FMath::Clamp(At.X,76.,933.);
            const bool Selected=I==B->TavernSelection;
            const bool Hover=Inside(P.Cursor,At.X-65,At.Y+14,130,32);
            P.Plate(At.X-65,At.Y+14,130,32,Ink,Hover?White:Selected?Gold:BronzeLine);
            P.Center(At.X,At.Y+20,ACrownGameMode::ClassName(ERecruitClass(I)).ToUpper(),11,Selected?Gold:White,115,true);
            if(Selected) P.Gem(At.X,At.Y+14,4,Gold);
        }
        P.Plate(1010,112,405,H-225);
        P.Gem(1212,112,6,Gold);
        P.Text(1035,141,TEXT("THE GARRISON"),10,Gold,true,130);
        if(B->TavernSelection<0)
        {
            P.Text(1035,168,TEXT("Choose a volunteer"),22,White);
            P.Text(1035,236,TEXT("Click a visitor to see their skill and cost."),13,Muted);
            P.Text(1035,266,TEXT("Recruits wait in reserve until deployed."),13,Muted);
        }
        else
        {
            const int32 I=B->TavernSelection;
            const ERecruitClass C=ERecruitClass(I);
            const TCHAR* Stats[]={TEXT("16 damage every 0.45s to one target"),TEXT("48 area damage every 1.7s"),TEXT("25 damage every 0.65s, blocks one"),TEXT("260 health, blocks three attackers")};
            P.Text(1035,165,ACrownGameMode::ClassName(C),27,White);
            P.Rule(1210,228,175);
            P.Text(1035,250,FString(CompanionSkill(C)).ToUpper(),13,Gold,true,105);
            P.Text(1035,286,Stats[I],13,White);
            P.Text(1035,317,I<2?TEXT("Station on the watch or sanctuary wall."):TEXT("Place on open ground on the causeway."),13,Muted);
            P.Text(1035,361,FString::Printf(TEXT("%d ready in reserve"),B->ReserveCount(C)),13,Teal,true);
            const int32 Cost=B->RecruitCost(C);
            P.Button(1035,H-226,350,TEXT("ENTER"),TEXT("Recruit"),FString::Printf(TEXT("%d embers"),Cost),B->Crystals>=Cost,true);
        }
        return P.Layer+3;
    }
    if (Dungeon)
    {
        DrawDungeonHUD(P,*B,H);
        return P.Layer+2;
    }
    // World labels are restrained so the architecture and telegraphs remain readable.
    if(Prep||Wave) {
        for(ACrownBuildSite* Site:B->Sites) {
            if(!IsValid(Site)) continue;
            const auto Anchor=Project(Site->GetActorLocation()+FVector(Site->SiteIndex==0?210:346,0,Site->SiteIndex==0?291:384));
            auto At=Anchor-FVector2D(114,35);
            if(At.X<90||At.X>1350||At.Y<-100||At.Y>H-150) continue;
            At.Y=FMath::Max(112.f,At.Y);
            const bool Selected=Site->SiteIndex==B->SelectedSite;
            const FLinearColor Edge=Selected?Gold:Muted;
            P.Lines({At+FVector2D(85,5),At+FVector2D(97,5),Anchor},Edge.CopyWithNewOpacity(.76f));
            P.Gem(Anchor.X,Anchor.Y,3,Edge);
            P.Plate(At.X-85,At.Y-10,170,33,Ink,Selected?Gold:BronzeLine);
            P.Text(At.X-75,At.Y-5,FString::Printf(TEXT("%s  %d/%d"),Site->SiteIndex==0?TEXT("NORTH WATCH"):TEXT("SANCTUARY"),Site->LivingCount(),Site->Capacity()),11,Selected?Gold:White,true);
            P.Bar(At.X-75,At.Y+15,150,3,Site->Health->Current/Site->Health->Maximum,Site->bCollapsed?Red:Teal);
        }
        for(ACrownDefender* D:B->Defenders)if(IsValid(D)&&!D->bDead&&!D->IsHidden()&&D->Health->Current<D->Health->Maximum){auto At=Project(D->GetActorLocation()+FVector(0,0,150));P.Bar(At.X-20,At.Y,40,3,D->Health->Current/D->Health->Maximum,Teal);}
    }
    for(ACrownMonster* M:B->Monsters)if(IsValid(M)&&!M->bResolved&&!M->bBoss&&M->bDefense==Wave&&M->Health->Current<M->Health->Maximum){auto At=Project(M->GetActorLocation()+FVector(0,0,120));if(At.Y>95&&At.Y<H-160)P.Bar(At.X-19,At.Y,38,3,M->Health->Current/M->Health->Maximum,Red);}
    if(B->bDragging&&(B->DragClass==ERecruitClass::Fighter||B->DragClass==ERecruitClass::Tank)) {
        for(int32 X=-8;X<=8;X++)for(int32 Y=0;Y<=13;Y++) {
            FVector Cell(6000+X*140,Y*140,29);if(!B->CanPlaceGround(Cell,B->DraggedDefender))continue;TArray<FVector2D> Ring;
            for(FVector O:{FVector(-65,-65,0),FVector(65,-65,0),FVector(65,65,0),FVector(-65,65,0),FVector(-65,-65,0)})Ring.Add(Project(Cell+O)*S);
            FSlateDrawElement::MakeLines(Out,Layer+1,G.ToPaintGeometry(),Ring,ESlateDrawEffect::None,FLinearColor(.25f,.65f,.6f,.25f),true,S);
        }
    }
    P.Layer+=3;
    // Unframed bands leave the centre clear for enemy windups and placement.
    P.Fade(0,0,1440,144,Ink,Ink.CopyWithNewOpacity(0.f),false);
    P.Fade(0,0,1440,86,Ink.CopyWithNewOpacity(.7f),Ink.CopyWithNewOpacity(.13f),false);
    P.Crest(36,29,37);
    P.Text(86,18,TEXT("The Last Sanctuary"),21,White);
    P.Text(87,55,Prep?TEXT("GARRISON PREPARATION"):TEXT("DEFEND THE FRONTIER"),10,Gold,true,145);
    if(B->Hero)
    {
        P.Text(366,26,TEXT("WARDEN"),11,White,true,120);
        P.Text(581,26,FString::Printf(TEXT("%d HP"),FMath::CeilToInt(B->Hero->Health->Current)),11,White,false,0,1.f);
        P.Bar(366,53,215,5,B->Hero->Health->Current/FMath::Max(B->Hero->Health->Maximum,1.f),Teal);
    }
    P.Center(720,17,Prep?TEXT("NEXT ASSAULT"):TEXT("ASSAULT"),10,Gold,135,true);
    P.Center(720,35,FString::Printf(TEXT("%d  /  3"),Prep?FMath::Min(B->Wave+1,3):B->Wave),17);
    P.Rule(720,77,128);
    P.Text(859,26,TEXT("CITY GATE"),11,White,true,120);
    P.Text(1074,26,FString::Printf(TEXT("%d%%"),FMath::CeilToInt(B->GateHealth->Current)),11,White,false,0,1.f);
    P.Bar(859,53,215,5,B->GateHealth->Current/FMath::Max(B->GateHealth->Maximum,1.f),Gold);
    P.Gem(1145,43,8,Gold);
    P.Text(1165,29,FString::Printf(TEXT("%d  EMBERS"),B->Crystals),13,Gold,true,70);
    P.Text(1329,32,TEXT("ESC  Pause"),12,Inside(Cursor,1320,0,120,86)?White:Muted,true);
    if(Wave)
    {
        const ACrownMonster* Boss=B->SiegeBoss.Get();
        if(IsValid(Boss)&&!Boss->bResolved)
        {
            P.Plate(22,103,322,56,Ink,Red);
            P.Text(36,112,Boss->bEnraged?TEXT("The Pale Regent / Unbound"):TEXT("The Pale Regent returns"),14,White,true);
            P.Bar(36,141,294,5,Boss->Health->Current/FMath::Max(Boss->Health->Maximum,1.f),Red);
        }
    }
    const float Bottom=H-(Prep?156:126);
    P.Fade(0,Bottom-44,1440,98,Ink.CopyWithNewOpacity(0.f),Ink,false);
    P.Box(0,Bottom+54,1440,H-Bottom-54,Ink);
    if(Prep)
    {
        P.Text(35,Bottom+26,TEXT("DEPLOY THE GARRISON"),11,Gold,true,105);
        P.Text(35,Bottom+54,TEXT("Drag a reserve to a tower"),13,White);
        P.Text(35,Bottom+77,TEXT("or an open ground post."),13,White);
        P.Text(35,Bottom+115,TEXT("ARROWS   Pan      WHEEL   Zoom"),11,Muted);
        for(int32 I=0;I<5;I++)
        {
            const ERecruitClass C=ERecruitClass(I);
            const int32 Ready=B->ReserveCount(C);
            const bool Available=I==4?B->Crystals>=B->RecruitCost(C):Ready>0;
            const float X=305+I*118;
            const FString Detail=I==4?FString::Printf(TEXT("%d embers"),B->RecruitCost(C)):
                Ready>0?FString::Printf(TEXT("%d ready"),Ready):FString(TEXT("No reserve"));
            P.Button(X,Bottom+35,108,TEXT(""),ACrownGameMode::ClassName(C),Detail,Available);
            if(I<4&&Ready>0) P.Gem(X+89,Bottom+79,4,Teal);
        }
        const ACrownBuildSite* Site=B->Sites.IsValidIndex(B->SelectedSite)?B->Sites[B->SelectedSite]:nullptr;
        const bool CanUpgrade=Site&&!Site->bCollapsed&&!Site->bUpgraded&&Site->LivingCount()>0&&B->Crystals>=B->UpgradeCost;
        const FString Cost=FString::Printf(TEXT("%d embers"),B->UpgradeCost);
        P.Button(901,Bottom+35,137,TEXT("U"),TEXT("Fortify"),Site&&Site->bUpgraded?TEXT("Fortified"):Cost,CanUpgrade);
        P.Button(1049,Bottom+35,137,TEXT("T"),TEXT("Tavern"),TEXT("Recruit allies"));
        P.Button(1197,Bottom+35,211,TEXT("SPACE"),TEXT("Begin siege"),TEXT("Start the next assault"),true,true);
        P.Text(305,Bottom+115,TEXT("WASD   Move        TAB   Select tower        O   Survey city        Drag deployed allies to reposition them."),11,Muted);
    }
    else if(B->Hero)
    {
        const ACrownHero& Hero=*B->Hero.Get();
        P.Text(35,Bottom+19,TEXT("RESOLVE"),11,Gold,true,120);
        P.Bar(35,Bottom+42,225,4,Hero.Stamina/100,Gold);
        P.Text(35,Bottom+60,TEXT("Hold LMB for a sword combo"),12,White);
        P.Text(35,Bottom+84,TEXT("WASD   Move       Mouse   Aim"),11,Muted);
        P.Button(305,Bottom+24,220,TEXT("SPACE / RMB"),TEXT("Dodge"),
            CooldownLabel(Hero.DodgeCooldown,TEXT("28 resolve")),Hero.Stamina>=28&&Hero.DodgeCooldown<=0);
        const FString Spell=Hero.bCharging?FString::Printf(TEXT("Charging   %d%%"),int32(Hero.SpellCharge/1.2f*100)):
            CooldownLabel(Hero.NovaCooldown,TEXT("45 resolve"));
        P.Button(545,Bottom+24,260,TEXT("HOLD Q"),TEXT("Cinder Nova"),Spell,Hero.NovaCooldown<=0&&Hero.Stamina>=45,true);
        const FString Flask=Hero.HealCooldown>0?CooldownLabel(Hero.HealCooldown):
            FString::Printf(TEXT("Flasks left   %d"),Hero.HealCharges);
        P.Button(825,Bottom+24,230,TEXT("F"),TEXT("Dawnsap"),Flask,Hero.HealCharges>0&&Hero.HealCooldown<=0);
        P.Text(1090,Bottom+25,TEXT("HOLD THE CAUSEWAY"),12,Gold,true,105);
        P.Text(1090,Bottom+52,FString::Printf(TEXT("%d hostiles   /   %d allies"),B->EnemiesLeft,B->LivingDeployed()),13,White);
        if(B->Casualties>0) P.Text(1090,Bottom+81,FString::Printf(TEXT("%d fallen this expedition"),B->Casualties),11,Muted);
    }
    if(B->NoticeTime>0&&!B->bDragging)
    {
        P.Layer+=2;
        const float Y=Bottom-39;
        const float Opacity=FMath::Min(1.f,B->NoticeTime*3.f);
        P.Fade(170,Y,200,36,Ink.CopyWithNewOpacity(0.f),Ink*Opacity);
        P.Box(370,Y,700,36,Ink*Opacity);
        P.Fade(1070,Y,200,36,Ink*Opacity,Ink.CopyWithNewOpacity(0.f));
        P.Center(720,Y+8,B->Notice,12,White.CopyWithNewOpacity(Opacity));
    }
    if(B->bDragging&&Cursor.X>=0)
    {
        P.Layer+=2;
        const float PX=FMath::Clamp(float(Cursor.X)+18,20.f,1100.f);
        const float PY=FMath::Clamp(float(Cursor.Y)-48,100.f,Bottom-60);
        const FLinearColor Edge=B->bPlacementValid?Teal:Red;
        P.Plate(PX,PY,290,36,Ink,Edge);
        P.Text(PX+10,PY+10,ACrownGameMode::ClassName(B->DragClass)+
            (B->bPlacementValid?TEXT(" / RELEASE TO DEPLOY"):TEXT(" / INVALID DROP")),11,Edge,true);
    }
    return P.Layer+3;
}

bool UCrownHUD::HandleClick(FVector2D Pixel)
{
    auto* B=Cast<ACrownGameMode>(UGameplayStatics::GetGameMode(this));auto* PC=GetOwningPlayer();if(!B||!PC)return false;
    int32 W,H;PC->GetViewportSize(W,H);float Scale=1440.f/FMath::Max(W,1),Height=H*Scale;FVector2D P=Pixel*Scale;
    const bool End=B->Phase==ECrownPhase::Victory||B->Phase==ECrownPhase::Defeat;
    if(B->Phase==ECrownPhase::Menu||B->bPaused||End){if(Inside(P,56,Height-127,480,66)){if(B->bPaused)B->TogglePause();else B->StartRun();}return true;}
    if(B->Phase==ECrownPhase::PartySelection)
    {
        const FPartyLayout Layout{Height};
        for (int32 I=0; I<2; ++I)
            if (Inside(P,Layout.CardX(I),Layout.SlotTop(),FPartyLayout::CardWidth,66))
            {
                B->SelectedPartySlot=I;
                B->ShowPortrait(int32(B->PartyChoices[I]));
            }
        for (int32 I=0; I<4; ++I)
            if (Inside(P,Layout.CardX(I%2),Layout.RoleY(I/2),FPartyLayout::CardWidth,66))
                B->ChoosePartyClass(ERecruitClass(I));
        if (Inside(P,56,Layout.LaunchY(),FPartyLayout::ButtonWidth,66)) B->LaunchExpedition();
        return true;
    }
    if(B->bOverworld){B->ToggleOverworld();return true;}
    if(B->bTavernOpen)
    {
        if(P.Y<88)
        {
            if(P.X>1250) B->ReturnFromTavern();
            return true;
        }
        if(P.X>1010&&P.Y>112&&P.Y<Height-100)
        {
            if(B->TavernSelection>=0&&Inside(P,1035,Height-226,350,66))
                B->Recruit(ERecruitClass(B->TavernSelection));
            return true;
        }
        for(int32 I=0;I<B->TavernVisitors.Num();I++)
        {
            FVector2D At;
            if(PC->ProjectWorldLocationToScreen(B->TavernVisitors[I]+FVector(0,0,-130),At)
                && Inside(P,FMath::Clamp(At.X*Scale,76.,933.)-65,At.Y*Scale+14,130,32))
            {
                B->SelectTavernVisitor(I);
                return true;
            }
        }
        return P.Y>Height-85;
    }
    if(B->Phase==ECrownPhase::Dungeon)return false;
    if(P.Y<86){if(P.X>1320)B->TogglePause();return true;}
    const bool Prep=B->Phase==ECrownPhase::Preparation;const float Bottom=Height-(Prep?156:126);
    if(P.Y<Bottom)return false;
    if(Prep){for(int32 I=0;I<5;I++)if(Inside(P,305+I*118,Bottom+35,108,66))B->BeginPlacement(ERecruitClass(I));if(Inside(P,901,Bottom+35,137,66))B->UpgradeTower();if(Inside(P,1049,Bottom+35,137,66))B->ToggleTavern();if(Inside(P,1197,Bottom+35,211,66))B->StartWave();}
    else if(B->Hero){if(Inside(P,305,Bottom+24,220,66))B->Hero->Dodge();if(Inside(P,545,Bottom+24,260,66))B->Hero->BeginCharge();if(Inside(P,825,Bottom+24,230,66))B->Hero->HealParty();}
    return true;
}

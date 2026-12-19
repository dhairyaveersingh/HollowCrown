#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/ActorComponent.h"
#include "Blueprint/UserWidget.h"
#include "CrownGame.generated.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;
class USphereComponent;
class UInputAction;
class UInputMappingContext;
class ACameraActor;
class UMaterialInterface;
class USoundWaveProcedural;
class UAudioComponent;
class ACrownBuildSite;
class ACrownDefender;
class UTexture2D;
class ACrownDynamicBeacon;

UENUM(BlueprintType)
enum class ECrownPhase : uint8 { Menu, PartySelection, Dungeon, Preparation, Wave, Victory, Defeat };
UENUM(BlueprintType)
enum class ERecruitClass : uint8 { Archer, Mage, Fighter, Tank, Cannon };
UENUM(BlueprintType)
enum class ERecruitStatus : uint8 { Reserve, Expedition, Deployed, Dead };

USTRUCT(BlueprintType)
struct FCrownRecruit
{
    GENERATED_BODY()
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 ID = INDEX_NONE;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FString Name;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) ERecruitClass Class = ERecruitClass::Archer;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) ERecruitStatus Status = ERecruitStatus::Reserve;
};
UENUM(BlueprintType)
enum class EMonsterState : uint8 { Idle, Chase, Attack, Route };

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCrownHealthChanged, float, Current, float, Maximum);

UCLASS(ClassGroup=(Crown), meta=(BlueprintSpawnableComponent))
class HOLLOWCROWN_API UCrownHealth : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health") float Maximum = 100.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Health") float Current = 100.f;
    UPROPERTY(BlueprintAssignable) FCrownHealthChanged OnChanged;
    UFUNCTION(BlueprintCallable) void ResetHealth(float NewMaximum);
    // Returns true when this hit reduces a living character to zero health.
    UFUNCTION(BlueprintCallable) bool Damage(float Amount);
    // Returns true when health increases. Healing cannot revive a fallen character.
    UFUNCTION(BlueprintCallable) bool Heal(float Amount);
};

UCLASS()
class HOLLOWCROWN_API ACrownHero : public APawn
{
    GENERATED_BODY()
public:
    ACrownHero();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrownHealth> Health;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Body;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float MoveSpeed = 340.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float AttackDamage = 28.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float AttackRange = 170.f;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> CharacterMesh;
    FVector Facing = FVector(0,1,0);
    float AttackCooldown = 0.f;
    float Invulnerability = 0.f;
    float Swing = 0.f;
    float VisualStride = 0.f;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) float Stamina=100;
    float DodgeTime=0, DodgeCooldown=0, NovaCooldown=0, SpellCharge=0, HealCooldown=0;
    int32 HealCharges=2, Combo=0;
    bool bCharging=false;
    FVector DashDirection;
    FVector MoveIntent=FVector::ZeroVector;
    float ComboReset=0;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ChargeVisual;
    void Dodge();
    void BeginCharge();
    void ReleaseCharge();
    void HealParty();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Sword;
    void Move(FVector Direction, float DeltaSeconds);
    void Attack();
    void Hurt(float Amount);
};

UCLASS()
class HOLLOWCROWN_API ACrownMonster : public AActor
{
    GENERATED_BODY()
public:
    ACrownMonster();
    virtual void Tick(float DeltaSeconds) override;
    void Initialize(bool bForDefense, bool bArmored, bool bWerewolf = false);
    void Hit(float Damage);
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrownHealth> Health;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Body;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI") float DetectionRange = 490.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI") float Speed = 125.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) EMonsterState State = EMonsterState::Idle;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bBoss = false;
    float Windup = 0.f;
    float AttackReach = 135.f;
    bool bEnraged = false;
    bool bCaster = false;
    float Stunned = 0;
    TWeakObjectPtr<AActor> DungeonTarget;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> AttackTell;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> CharacterMesh;
    bool bDefense = false;
    bool bTough = false;
    bool bResolved = false;
    int32 RouteIndex = 1;
    float RouteProgress = 0.f;
    float Cooldown = 0.f;
    float Flash = 0.f;
    TWeakObjectPtr<ACrownDefender> EngagedDefender;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Torso;
private:
    void UpdatePresentation(float DeltaSeconds);
    void TickDungeon(class ACrownGameMode& GameMode, float DeltaSeconds);
    void FaceDirection(const FVector& Direction);
    void MoveTowardsPlayer(const AActor& Target, float DeltaSeconds);
    void Attack(class ACrownGameMode& GameMode);
    void StrikeDungeonTarget(class ACrownGameMode& GameMode, AActor* Target);
    void Die();
    void TickSiege(class ACrownGameMode& GameMode, float DeltaSeconds);
    void BuildSiegeRegentVisuals();
    void TickSiegeRegent(class ACrownGameMode& GameMode, float DeltaSeconds);
};

UCLASS()
class HOLLOWCROWN_API ACrownPickup : public AActor
{
    GENERATED_BODY()
public:
    ACrownPickup();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Value = 15;
    FVector Origin;
    float Age = 0;
};

UCLASS()
class HOLLOWCROWN_API ACrownDefender : public AActor
{
    GENERATED_BODY()
public:
    ACrownDefender();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrownHealth> Health;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) ERecruitClass Class = ERecruitClass::Archer;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 RecruitID = INDEX_NONE;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<ACrownBuildSite> Site;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Damage = 16.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Interval = .45f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Range = 800.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float GuardRadius = 270.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bDead = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bDungeonCompanion = false;
    int32 PartySlot = INDEX_NONE;
    float DamageGrace = 0.f;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> CharacterMesh;
    FVector Home;
    float Cooldown = 0.f;
    int32 BlockCapacity = 1;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Weapon;
    void Initialize(ERecruitClass NewClass, int32 ID, ACrownBuildSite* NewSite);
    bool IsMelee() const;
    void Hit(float Amount);
    void Die();
    void TickDungeon(float DeltaSeconds);
    ACrownMonster* FindTarget() const;
};

UCLASS()
class HOLLOWCROWN_API ACrownBuildSite : public AActor
{
    GENERATED_BODY()
public:
    ACrownBuildSite();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrownHealth> Health;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<ACrownDefender> Occupant;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bGround = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bCollapsed = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bUpgraded = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 SiteIndex = 0;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Platform;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Structure;
    UPROPERTY() TArray<TObjectPtr<ACrownDefender>> Garrison;
    int32 Capacity() const { return bGround?1:(SiteIndex==0?3:6); }
    int32 LivingCount() const;
    FVector DeploymentOffset() const;
    void Rebuild();
    void Upgrade();
    void Hit(float Amount);
};

UCLASS()
class HOLLOWCROWN_API ACrownGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ACrownGameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) ECrownPhase Phase = ECrownPhase::Menu;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Crystals = 60;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Wave = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 EnemiesLeft = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrownHealth> GateHealth;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Economy") int32 ArcherCost = 40;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Economy") int32 MageCost = 60;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Economy") int32 FighterCost = 35;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Economy") int32 TankCost = 50;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Economy") int32 UpgradeCost = 35;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Economy") int32 WaveReward = 30;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wave") float SpawnInterval = 1.7f;
    UPROPERTY() TObjectPtr<ACrownHero> Hero;
    UPROPERTY() TObjectPtr<ACameraActor> Camera;
    UPROPERTY() TArray<TObjectPtr<ACrownMonster>> Monsters;
    UPROPERTY() TArray<TObjectPtr<ACrownPickup>> Pickups;
    UPROPERTY() TArray<TObjectPtr<ACrownBuildSite>> Sites;
    UPROPERTY() TArray<TObjectPtr<AActor>> RunActors;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<FCrownRecruit> Recruits;
    UPROPERTY() TArray<TObjectPtr<ACrownDefender>> Defenders;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bTavernOpen = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Casualties = 0;
    FVector TavernLocation = FVector(6550,-1100,50);
    FString LastCasualty;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<TObjectPtr<ACrownDefender>> DungeonParty;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<ERecruitClass> PartyChoices = {ERecruitClass::Archer,ERecruitClass::Tank};
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 SelectedPartySlot = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<ACrownMonster> DungeonBoss;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<ACrownMonster> SiegeBoss;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bWerewolfCleared = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 TavernSelection = INDEX_NONE;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> ClassSprites;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> TavernMarkers;
    TArray<FVector> TavernVisitors;
    TArray<FVector> HeroTrail;
    FVector TavernRoom = FVector(12000,0,0);
    TArray<FVector> Route;
    FVector Exit = FVector(0,2520,50);
    int32 SelectedSite = INDEX_NONE;
    int32 SpawnedThisWave = 0;
    int32 WaveSize = 0;
    float SpawnClock = 0.f;
    float Elapsed = 0.f;
    float NoticeTime = 0.f;
    FString Notice;
    bool bPaused = false;
    bool bAudio = true;
    UFUNCTION(BlueprintCallable) void StartRun();
    UFUNCTION(BlueprintCallable) void LaunchExpedition();
    UFUNCTION(BlueprintCallable) void ChoosePartyClass(ERecruitClass Class);
    UFUNCTION(BlueprintCallable) void EnterFortress();
    UFUNCTION(BlueprintCallable) void SelectTavernVisitor(int32 ClassIndex);
    void BuildTavernRoom();
    AActor* FindDungeonTarget(const ACrownMonster* Monster) const;
    bool IsDungeonMemberAlive(const AActor* Member) const;
    void DamageDungeonMember(AActor* Member, float Damage);
    void ReturnFromTavern();
    UFUNCTION(BlueprintCallable) void StartWave();
    UFUNCTION(BlueprintCallable) bool Recruit(ERecruitClass Class);
    UFUNCTION(BlueprintCallable) bool DeployRecruit(ERecruitClass Class);
    UFUNCTION(BlueprintCallable) void ToggleTavern();
    UFUNCTION(BlueprintPure) int32 RecruitCost(ERecruitClass Class) const;
    UFUNCTION(BlueprintPure) int32 ReserveCount(ERecruitClass Class) const;
    UFUNCTION(BlueprintPure) int32 LivingDeployed() const;
    void RegisterDeath(ACrownDefender* Defender);
    ACrownDefender* FindBlocker(ACrownMonster* Monster) const;
    ACrownBuildSite* FindSiegeTarget(const ACrownMonster* Monster) const;
    static FString ClassName(ERecruitClass Class);
    UFUNCTION(BlueprintCallable) bool UpgradeTower();
    UFUNCTION(BlueprintCallable) void TogglePause();
    void ResolveMonster(ACrownMonster* Monster, bool bReachedGate);
    void Finish(bool bWin);
    void Interact();
    void Notify(const FString& Text);
    void Cue(int32 Kind);
    void SpawnPickup(FVector Position, int32 Value);
    UPROPERTY() TObjectPtr<ACrownDynamicBeacon> Beacon;
    bool bBeaconInspect = false;
    FTransform BeaconPreviousCamera;
    float BeaconPreviousWidth = 3000;
    void ToggleBeaconInspection();
    void BuildWorld();
    void BuildPortraitStage();
    void ShowPortrait(int32 Role);
    void UpdateArtDirection();
    void RunGallery(const FString& Directory);
    UPROPERTY() TObjectPtr<AActor> DungeonSet;
    UPROPERTY() TObjectPtr<AActor> FortressSet;
    UPROPERTY() TArray<TObjectPtr<AActor>> TavernSet;
    UPROPERTY() TObjectPtr<AActor> PortraitStage;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Portrait;
    UPROPERTY() TArray<TObjectPtr<AActor>> Archways;
    UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> FireLights;
    UPROPERTY() TObjectPtr<AActor> ReturnSeal;
    int32 PortraitRole = INDEX_NONE;
    float PortraitAge = 0.f;
    float CameraLens = 70.f;
    void TickAmbience();
    UPROPERTY() TObjectPtr<USoundWaveProcedural> AmbienceSound;
    UPROPERTY() TObjectPtr<UAudioComponent> AmbienceAudio;
    int64 AmbienceSample=0;
    float WindNoise=0;
    void BuildFrontierArt();
    UFUNCTION(BlueprintCallable) bool DeployAt(ERecruitClass Class, FVector Point, ACrownBuildSite* Tower=nullptr, ACrownDefender* Moving=nullptr);
    bool CanPlaceGround(FVector Point,const ACrownDefender* Ignore=nullptr) const;
    FVector SnapCell(FVector Point) const;
    void BeginPlacement(ERecruitClass Class,ACrownDefender* Moving=nullptr);
    void CancelPlacement();
    bool PlacementAvailable() const;
    UPROPERTY() TObjectPtr<ACrownDefender> DraggedDefender;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> PlacementMarker;
    UPROPERTY() TObjectPtr<AActor> PlacementGhost;
    UPROPERTY() TObjectPtr<ACrownBuildSite> HoverTower;
    bool bDragging=false;
    bool bPlacementValid=false;
    ERecruitClass DragClass=ERecruitClass::Fighter;
    FVector PlacementPoint;
    static float CityFrontY(float X);

    void SetBattleCamera();
    void UpdateDungeonCamera(float DeltaSeconds);
    static constexpr float DefaultDungeonPitch = -44.f;
    static constexpr float DungeonBoomLength = 860.f;
    float DungeonYaw = 90.f;
    float DungeonPitch = DefaultDungeonPitch;
    float DungeonArm = DungeonBoomLength;
    float DungeonZoom = DungeonBoomLength;
    void ToggleOverworld();
    bool bOverworld = false;
    FVector CameraPan = FVector::ZeroVector;
    float BattleZoom = 1.f;
    FTransform OverworldPreviousCamera;
    bool bPreviousPerspective = false;
    void SpawnDungeon();
    void RunSmokeTests();
private:
    UPROPERTY() TArray<TObjectPtr<USoundWaveProcedural>> ActiveSounds;
    void RecordDungeonCombatDemo(const FString& OutputDirectory, bool bShowHealth);
};

UCLASS()
class HOLLOWCROWN_API ACrownController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    virtual void PlayerTick(float DeltaSeconds) override;
    UPROPERTY() TObjectPtr<class UCrownHUD> Display;
    UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
    UPROPERTY() TArray<TObjectPtr<UInputAction>> Actions;
    void InspectBeacon();
    void Cannon();
    void Overworld();
    void BeaconLight();
    void BeaconSatellite();
    void Primary();
    void ReleasePrimary();
    void CancelDrag();
    void UpdatePlacement();
    void DodgeOrCancel();
    void ChargeSpell();
    void ReleaseSpell();
    void Heal();
    void AimAttack();
    void Interact();
    void Rapid();
    void Heavy();
    void Fighter();
    void Tank();
    void Tavern();
    void ConfirmRecruit();
    void Upgrade();
    void NextWave();
    void Pause();
    void Restart();
    void ToggleAudio();
    void SelectNext();
    void SyncDungeonInput(bool bCapture);
private:
    bool bDungeonInputCaptured = false;
};

UCLASS()
class HOLLOWCROWN_API UCrownHUD : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
        const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer,
        const FWidgetStyle& Style, bool bParentEnabled) const override;
    bool HandleClick(FVector2D PixelPosition);
};

UCLASS()
class HOLLOWCROWN_API ACrownSpellBolt : public AActor
{
    GENERATED_BODY()
public:
    ACrownSpellBolt();
    virtual void Tick(float Dt) override;
    FVector Direction=FVector::ForwardVector;
    float Age=0;
    TWeakObjectPtr<AActor> Caster;
    void Initialize(FVector Aim,AActor* Source);
};

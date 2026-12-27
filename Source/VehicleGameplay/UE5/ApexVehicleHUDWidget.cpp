#include "ApexVehicleHUDWidget.h"

#ifdef WITH_UNREAL_ENGINE

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"

TSharedRef<SWidget> UApexVehicleHUDWidget::RebuildWidget()
{
    if (!WidgetTree->RootWidget)
    {
        UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HUDRoot"));
        WidgetTree->RootWidget = Root;

        auto AddText = [&](const FName Name, FVector2D Pos, const FString& Initial) -> UTextBlock* {
            UTextBlock* TB = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
            TB->SetText(FText::FromString(Initial));
            UCanvasPanelSlot* Slot = Root->AddChildToCanvas(TB);
            Slot->SetPosition(Pos);
            Slot->SetAutoSize(true);
            return TB;
        };

        auto AddBar = [&](const FName Name, FVector2D Pos, FVector2D Size, FLinearColor Color) -> UProgressBar* {
            UProgressBar* PB = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Name);
            PB->SetFillColorAndOpacity(Color);
            UCanvasPanelSlot* Slot = Root->AddChildToCanvas(PB);
            Slot->SetPosition(Pos);
            Slot->SetSize(Size);
            return PB;
        };

        PositionText = AddText(TEXT("PositionText"), FVector2D(40.0f, 30.0f), TEXT("1st / 1"));
        LapText = AddText(TEXT("LapText"), FVector2D(40.0f, 65.0f), TEXT("LAP 1 / 3"));
        TimerText = AddText(TEXT("TimerText"), FVector2D(40.0f, 100.0f), TEXT("00:00.000"));
        CheckpointText = AddText(TEXT("CheckpointText"), FVector2D(40.0f, 135.0f), TEXT("CP 1 / 10"));
        RaceProgressBar = AddBar(TEXT("RaceProgressBar"), FVector2D(40.0f, 175.0f), FVector2D(260.0f, 14.0f), FLinearColor(0.2f, 0.8f, 1.0f));

        SpeedText = AddText(TEXT("SpeedText"), FVector2D(1560.0f, 820.0f), TEXT("0 KM/H"));
        GearText = AddText(TEXT("GearText"), FVector2D(1760.0f, 820.0f), TEXT("1"));
        RPMBar = AddBar(TEXT("RPMBar"), FVector2D(1560.0f, 875.0f), FVector2D(280.0f, 18.0f), FLinearColor(1.0f, 0.35f, 0.1f));
        NitroBar = AddBar(TEXT("NitroBar"), FVector2D(1560.0f, 905.0f), FVector2D(280.0f, 14.0f), FLinearColor(0.1f, 0.7f, 1.0f));

        // Interactive touch buttons wired directly to real vehicle controls
        TouchThrottleBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("TouchThrottleBtn"));
        TouchThrottleBtn->OnPressed.AddDynamic(this, &UApexVehicleHUDWidget::OnTouchThrottlePressed);
        TouchThrottleBtn->OnReleased.AddDynamic(this, &UApexVehicleHUDWidget::OnTouchThrottleReleased);
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(TouchThrottleBtn))
        {
            S->SetPosition(FVector2D(1700.0f, 680.0f));
            S->SetSize(FVector2D(120.0f, 120.0f));
        }

        TouchBrakeBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("TouchBrakeBtn"));
        TouchBrakeBtn->OnPressed.AddDynamic(this, &UApexVehicleHUDWidget::OnTouchBrakePressed);
        TouchBrakeBtn->OnReleased.AddDynamic(this, &UApexVehicleHUDWidget::OnTouchBrakeReleased);
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(TouchBrakeBtn))
        {
            S->SetPosition(FVector2D(1550.0f, 700.0f));
            S->SetSize(FVector2D(110.0f, 100.0f));
        }

        TouchNitroBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("TouchNitroBtn"));
        TouchNitroBtn->OnPressed.AddDynamic(this, &UApexVehicleHUDWidget::OnTouchNitroPressed);
        TouchNitroBtn->OnReleased.AddDynamic(this, &UApexVehicleHUDWidget::OnTouchNitroReleased);
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(TouchNitroBtn))
        {
            S->SetPosition(FVector2D(1700.0f, 540.0f));
            S->SetSize(FVector2D(110.0f, 90.0f));
        }
    }
    return Super::RebuildWidget();
}

void UApexVehicleHUDWidget::BindVehiclePawn(AApexVehiclePawn* InPawn)
{
    BoundPawn = InPawn;
}

void UApexVehicleHUDWidget::OnTouchThrottlePressed() { bTouchThrottleHeld = true; }
void UApexVehicleHUDWidget::OnTouchThrottleReleased() { bTouchThrottleHeld = false; }
void UApexVehicleHUDWidget::OnTouchBrakePressed() { bTouchBrakeHeld = true; }
void UApexVehicleHUDWidget::OnTouchBrakeReleased() { bTouchBrakeHeld = false; }
void UApexVehicleHUDWidget::OnTouchNitroPressed() { bTouchNitroHeld = true; }
void UApexVehicleHUDWidget::OnTouchNitroReleased() { bTouchNitroHeld = false; }

void UApexVehicleHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (BoundPawn && (bTouchThrottleHeld || bTouchBrakeHeld || bTouchNitroHeld))
    {
        BoundPawn->FeedTouchInput(false, false, bTouchThrottleHeld, bTouchBrakeHeld, false, bTouchNitroHeld);
    }
    RefreshHUD();
}

void UApexVehicleHUDWidget::RefreshHUD()
{
    if (!BoundPawn) return;
    const auto HUD = BoundPawn->GetCoreController().BuildCurrentHUDState();

    if (SpeedText) SpeedText->SetText(FText::FromString(FString::Printf(TEXT("%d %s"), HUD.DisplaySpeed, UTF8_TO_TCHAR(HUD.SpeedUnit.c_str()))));
    if (GearText) GearText->SetText(FText::FromString(UTF8_TO_TCHAR((HUD.GearText + " [" + HUD.TransmissionBadge + "]").c_str())));
    if (RPMBar)
    {
        RPMBar->SetPercent(HUD.RPMNormalized);
        RPMBar->SetFillColorAndOpacity(HUD.bShiftLightWarning ? FLinearColor::Red : FLinearColor(1.0f, 0.45f, 0.08f));
    }
    if (NitroBar) NitroBar->SetPercent(HUD.NitroNormalized);
    if (PositionText) PositionText->SetText(FText::FromString(UTF8_TO_TCHAR(HUD.PositionText.c_str())));
    if (LapText) LapText->SetText(FText::FromString(UTF8_TO_TCHAR(HUD.LapText.c_str())));
    if (TimerText) TimerText->SetText(FText::FromString(UTF8_TO_TCHAR(HUD.CurrentLapTimeText.c_str())));
    if (CheckpointText) CheckpointText->SetText(FText::FromString(UTF8_TO_TCHAR(HUD.CheckpointText.c_str())));
    if (RaceProgressBar) RaceProgressBar->SetPercent(HUD.RaceProgressNormalized);
}

#endif // WITH_UNREAL_ENGINE

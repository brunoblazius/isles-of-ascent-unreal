#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "IoAHudWidget.generated.h"

class UIoAInventoryComponent;
class UIoAItemData;
class UHorizontalBox;
class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;

/** Always-on HUD: "[E] Coletar X" prompt, "+N item" toast and the panel key hints. */
UCLASS()
class ISLESOFASCENT_API UIoAHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Init(UIoAInventoryComponent* InInventory);

	/** Hides the prompt and hints while a full-screen panel is open. */
	void SetPanelOpen(bool bOpen);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION()
	void ShowGain(UIoAItemData* Item, int32 Count);

	UFUNCTION()
	void ShowNotice(const FText& Message);

	UFUNCTION()
	void RefreshHotbar();

	void ShowToast(const FText& Text, UTexture2D* Icon, const FLinearColor& Color);

	void BuildTree();

	TWeakObjectPtr<UIoAInventoryComponent> Inventory;
	float ToastTimeLeft = 0.f;
	bool bPanelOpen = false;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Prompt;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptText;

	/** "E" or "Clique", depending on how the resource in reach is harvested. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptKey;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Toast;

	UPROPERTY(Transient)
	TObjectPtr<UImage> ToastIcon;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ToastText;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Hints;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> HotbarRow;

	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> HealthBar;

	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> BreathBar;

	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> StaminaBar;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> BreathRow;

	/** Hull of the boat the player is on or mending, while it is damaged. */
	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> HullBar;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> HullRow;

	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> ThirstBar;

	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> HungerBar;

	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> WarmthBar;

	/** Day and hour, above the bars. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ClockText;

	/** What the cold is doing ("Com frio", "Aquecendo na fogueira"...). */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ChillText;

	/** "Chovendo" / "Abrigado da chuva" above the health bar while it rains. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WeatherText;

	/** Centre of the screen while a bow is drawn: brightens as the string comes back. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Crosshair;

	/** Wind arrow, shown while sailing. */
	void RefreshWind(const class AIoABoat* Boat);

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Wind;

	UPROPERTY(Transient)
	TObjectPtr<UImage> WindArrow;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WindText;

	/** Arrows left, under the crosshair while a bow is in hand. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AmmoText;
};

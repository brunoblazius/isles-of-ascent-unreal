#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "IoAScreenWidget.generated.h"

class UButton;
class UIoAInventoryComponent;
class UIoAItemSlotWidget;

/** Click target for buttons built in code: runs whatever lambda the screen gave it. */
UCLASS()
class UIoAPanelAction : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void Run();

	UFUNCTION()
	void RunValue(float Value);

	TFunction<void()> OnRun;

	TFunction<void(float)> OnValue;
};

/**
 * Base for the full-screen panels (inventory, crafting). Subclasses build their widget tree in code
 * and rebuild their dynamic parts in Refresh(), which runs whenever the inventory replicates.
 */
UCLASS(Abstract)
class ISLESOFASCENT_API UIoAScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void Init(UIoAInventoryComponent* InInventory);

	bool IsOpen() const { return bOpen; }
	virtual void SetOpen(bool bInOpen);

	/** ESC while the screen is open: true when the screen used it (closing a popup), so the screen stays open. */
	virtual bool HandleEscape() { return false; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void BuildTree() PURE_VIRTUAL(UIoAScreenWidget::BuildTree, );

	virtual void Refresh() PURE_VIRTUAL(UIoAScreenWidget::Refresh, );

	UFUNCTION()
	void HandleInventoryChanged() { RequestRefresh(); }

	/** Wires Button's click to Callback; the handler lives until the next Refresh clears Actions. */
	void OnClick(UButton* Button, TFunction<void()> Callback);

	/** Runs Change while Slider moves and Done when it is let go. */
	void OnSlide(class USlider* Slider, TFunction<void(float)> Change, TFunction<void()> Done);

	/** Runs Enter/Leave when the mouse moves onto / off Button. */
	void OnHover(UButton* Button, TFunction<void()> Enter, TFunction<void()> Leave);

	/** Rebuilds on the next tick, so a button can trigger it from its own click handler. */
	void RequestRefresh() { bRefreshPending = true; }

	/**
	 * Makes Frame the screen's root: centred over a darkened, blurred view of the game, scaled down to fit
	 * small resolutions (never up), and faded/scaled in when the screen opens.
	 */
	void SetScreenFrame(UWidget* Frame, bool bFillScreen = false);

	/** A new item cell owned by this screen (see UIoAItemSlotWidget). Height <= 0 = square. */
	UIoAItemSlotWidget* MakeSlot(float Width, float Height = 0.f);

	/** Seconds since the screen last opened (for small per-screen animations). */
	float GetOpenTime() const { return OpenTime; }

	/** A stack let go outside the panel is thrown on the ground (from the bag or worn). */
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	TWeakObjectPtr<UIoAInventoryComponent> Inventory;
	bool bOpen = false;
	float OpenTime = 0.f;

	/** What SetScreenFrame animates. */
	UPROPERTY(Transient)
	TObjectPtr<UWidget> AnimatedFrame;

	UPROPERTY(Transient)
	TObjectPtr<class UBackgroundBlur> Blur;
	bool bRefreshPending = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UIoAPanelAction>> Actions;
};

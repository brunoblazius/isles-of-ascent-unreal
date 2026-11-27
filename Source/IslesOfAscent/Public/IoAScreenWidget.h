#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "IoAScreenWidget.generated.h"

class UButton;
class UIoAInventoryComponent;

/** Click target for buttons built in code: runs whatever lambda the screen gave it. */
UCLASS()
class UIoAPanelAction : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void Run();

	TFunction<void()> OnRun;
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

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void BuildTree() PURE_VIRTUAL(UIoAScreenWidget::BuildTree, );

	virtual void Refresh() PURE_VIRTUAL(UIoAScreenWidget::Refresh, );

	UFUNCTION()
	void HandleInventoryChanged() { RequestRefresh(); }

	/** Wires Button's click to Callback; the handler lives until the next Refresh clears Actions. */
	void OnClick(UButton* Button, TFunction<void()> Callback);

	/** Runs Enter/Leave when the mouse moves onto / off Button. */
	void OnHover(UButton* Button, TFunction<void()> Enter, TFunction<void()> Leave);

	/** Rebuilds on the next tick, so a button can trigger it from its own click handler. */
	void RequestRefresh() { bRefreshPending = true; }

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	TWeakObjectPtr<UIoAInventoryComponent> Inventory;
	bool bOpen = false;
	bool bRefreshPending = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UIoAPanelAction>> Actions;
};

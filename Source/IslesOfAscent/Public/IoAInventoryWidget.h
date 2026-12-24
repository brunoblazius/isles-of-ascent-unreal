#pragma once

#include "CoreMinimal.h"
#include "IoAItemData.h"
#include "IoAScreenWidget.h"
#include "IoAInventoryWidget.generated.h"

class UImage;
class UIoAItemData;
class UMaterialInstanceDynamic;
class USceneCaptureComponent2D;
class UTextBlock;
class UTextureRenderTarget2D;
class UUniformGridPanel;
class UVerticalBox;

/**
 * Tab screen: backpack grid on the left (with how full it is), worn slots around a live 3D preview of the character
 * on the right. Stacks are dragged to reorder them, onto an equipment slot to wear them and back to the bag to take
 * them off; right click equips or takes off, left click uses (eat, drink, place, wear).
 */
UCLASS()
class ISLESOFASCENT_API UIoAInventoryWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

public:
	virtual void SetOpen(bool bInOpen) override;

	/** Bag item under the mouse, so number keys can file it into the hotbar. */
	UIoAItemData* GetHoveredItem() const { return HoveredItem.Get(); }

	/** Bag slot under the mouse right now (INDEX_NONE = none). */
	int32 GetBagSlotUnderMouse() const;

protected:
	virtual void BuildTree() override;
	virtual void Refresh() override;
	virtual void NativeDestruct() override;

private:
	void StartPreview();
	void StopPreview();

	TWeakObjectPtr<UIoAItemData> HoveredItem;

	UPROPERTY(Transient)
	TObjectPtr<UUniformGridPanel> BagGrid;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BagCaption;

	/** Total armour of what is worn, beside "Equipamento". */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ProtectionCaption;

	void FillEquipColumn(UVerticalBox* Column, const TArray<EIoAEquipSlot>& Slots);

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> LeftSlots;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> RightSlots;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> HandSlot;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Preview;

	UPROPERTY(Transient)
	TObjectPtr<USceneCaptureComponent2D> PreviewCapture;

	/** Lights the character for the preview at night, on this screen only. */
	UPROPERTY(Transient)
	TObjectPtr<class UPointLightComponent> PreviewLight;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> PreviewTarget;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PreviewMaterial;
};

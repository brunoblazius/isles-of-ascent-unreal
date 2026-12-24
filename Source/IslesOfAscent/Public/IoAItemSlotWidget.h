#pragma once

#include "CoreMinimal.h"
#include "Blueprint/DragDropOperation.h"
#include "Blueprint/UserWidget.h"
#include "IoAItemData.h"
#include "IoAItemSlotWidget.generated.h"

class AActor;
class UBorder;
class UImage;
class UTextBlock;

/** Where a dragged stack came from. */
UENUM()
enum class EIoASlotSource : uint8
{
	None,
	Bag,
	Equip,
	Chest,
	StationOutput,
};

/** A stack being dragged between the panels' slots. */
UCLASS()
class ISLESOFASCENT_API UIoAItemDragOp : public UDragDropOperation
{
	GENERATED_BODY()

public:
	EIoASlotSource Source = EIoASlotSource::None;

	/** Index in its list (bag slot, chest slot, output slot). */
	int32 Index = INDEX_NONE;

	UPROPERTY()
	TObjectPtr<UIoAItemData> Item;

	int32 Count = 0;

	EIoAEquipSlot EquipSlot = EIoAEquipSlot::None;

	/** The chest or station it came from. */
	TWeakObjectPtr<AActor> SourceActor;
};

/**
 * One item cell, shared by every panel (bag, equipment, chest, station output, drop areas).
 * Shows the icon and the count in the corner, a gold outline on hover and while something is dragged over it,
 * and a tooltip with the item's name, description and stats. Left click, right click, drag and drop
 * run the callbacks the panel gives it; the cell itself changes nothing.
 */
UCLASS()
class ISLESOFASCENT_API UIoAItemSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Builds the cell (call once, right after CreateWidget). Height <= 0 = square. */
	void Setup(float InWidth, float InHeight = 0.f);

	/** Item shown (null = empty cell, with the placeholder glyph and label when given). */
	void SetItem(UIoAItemData* InItem, int32 InCount, float InWear = 0.f);

	/** Faded icon and caption of an empty equipment slot or a drop area. */
	void SetPlaceholder(UTexture2D* Glyph, const FText& Label);

	/** Caption under the icon (equipment slots). */
	void SetLabel(const FText& Label);

	void SetSelected(bool bInSelected);

	/** Where this cell's stack is, for the drag it starts. */
	void SetSource(EIoASlotSource InSource, int32 InIndex, AActor* InActor = nullptr, EIoAEquipSlot InEquipSlot = EIoAEquipSlot::None);

	bool bDraggable = true;

	TFunction<void()> OnLeftClick;
	TFunction<void()> OnRightClick;
	TFunction<void()> OnHoverChanged;
	TFunction<void(UIoAItemDragOp*)> OnDropped;

	/** Extra lines for the tooltip (e.g. "Clique direito: vestir"). */
	FText Hint;

	UIoAItemData* GetItem() const { return Item; }
	bool IsHovered() const { return bHovered; }

protected:
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragEnter(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragCancelled(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

private:
	void UpdateLook();
	void UpdateTooltip();

	UPROPERTY(Transient)
	TObjectPtr<UIoAItemData> Item;

	int32 Count = 0;
	float Wear = 0.f;
	float Width = 80.f;
	float Height = 80.f;
	bool bHovered = false;
	bool bDragOver = false;
	bool bSelected = false;
	bool bPressed = false;
	bool bDragging = false;

	EIoASlotSource Source = EIoASlotSource::None;
	int32 SourceIndex = INDEX_NONE;
	TWeakObjectPtr<AActor> SourceActor;
	EIoAEquipSlot EquipSlot = EIoAEquipSlot::None;

	TWeakObjectPtr<UTexture2D> PlaceholderGlyph;
	FText PlaceholderLabel;
	FText Label;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Icon;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CountText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LabelText;

	/** Durability left, along the bottom. */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> WearHolder;
};

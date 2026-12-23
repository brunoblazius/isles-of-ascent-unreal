#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "IoARecipeData.h"
#include "IoAScreenWidget.h"
#include "IoATechTreeWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UEditableTextBox;
class UHorizontalBox;
class UImage;
class UIoATechTreeWidget;
class UMaterialInstanceDynamic;
class UTextBlock;
class UVerticalBox;

/** How a technology looks on the tree. */
enum class EIoATechState : uint8
{
	Locked,
	Available,
	Unlocked,
};

/**
 * One technology on the tree: a square with the item's icon, its name below and a state badge in the corner.
 * Paints nothing itself every frame (no tick); the tree drives hover and unlock animations.
 */
UCLASS(meta = (DisableNativeTick))
class ISLESOFASCENT_API UIoATechNode : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UIoARecipeData* InRecipe);
	void SetLook(EIoATechState InState, bool bInSelected, bool bInOnPath, bool bInMatch);

	UIoARecipeData* GetRecipe() const { return Recipe.Get(); }
	EIoATechState GetState() const { return State; }

	/** Animated by the tree. */
	float Scale = 1.f;
	float TargetScale = 1.f;

	TFunction<void(UIoATechNode*)> OnHovered;
	TFunction<void(UIoATechNode*)> OnUnhovered;
	TFunction<void(UIoATechNode*)> OnClicked;

	/** Size of the square, and of the whole node (square + name). */
	static constexpr float Box = 100.f;
	static constexpr float Width = 156.f;
	static constexpr float Height = 152.f;

protected:
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	TWeakObjectPtr<UIoARecipeData> Recipe;
	EIoATechState State = EIoATechState::Locked;
	bool bHovered = false;
	bool bSelected = false;
	bool bOnPath = false;
	bool bMatch = false;
	void Restyle();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Square;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Icon;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Glow;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Badge;

	UPROPERTY(Transient)
	TObjectPtr<UImage> BadgeGlyph;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Name;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GreyIcon;
};

/** One connection, already routed in tree space (a polyline with rounded corners and an arrow at the end). */
struct FIoATechLink
{
	TArray<FVector2D> Points;
	TWeakObjectPtr<UIoARecipeData> From;
	TWeakObjectPtr<UIoARecipeData> To;
	/** 0 locked path, 1 path open (its start is unlocked). */
	bool bOpen = false;
	bool bHighlighted = false;
	/** 0..1: how much of a newly opened path is lit (it grows from its start). */
	float Reveal = 1.f;
	float Length = 0.f;
};

/** Draws every connection of the tree in one layer behind the nodes. */
UCLASS(meta = (DisableNativeTick))
class ISLESOFASCENT_API UIoATechLinks : public UUserWidget
{
	GENERATED_BODY()

public:
	TArray<FIoATechLink> Links;

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};

/** The pannable, zoomable area holding the tree. Drag on the background to move, wheel to zoom at the cursor. */
UCLASS()
class ISLESOFASCENT_API UIoATechView : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Builds the layers (call once). */
	void Setup();

	UCanvasPanel* GetTreeCanvas() const { return World; }
	UCanvasPanel* GetOverlayLayer() const { return OverlayLayer; }

	/** Size of what is in the world (for limits and fitting). */
	FVector2D ContentSize = FVector2D(1000.f, 600.f);

	float GetZoom() const { return TargetZoom; }
	FVector2D GetOffset() const { return TargetOffset; }
	FVector2D GetViewSize() const;

	void SetView(FVector2D Offset, float Zoom, bool bInstant);
	void ZoomBy(float Factor, TOptional<FVector2D> AroundLocal = {});
	/** Whole tree in view (zoom between 40% and 100%); bReadable: the width only, at 80% or more, from the top. */
	void Fit(bool bInstant, bool bReadable = false);
	/** Puts a point of the tree in the middle of the view. */
	void CenterOn(FVector2D TreePoint, bool bInstant);
	/** Tree point to a position in this widget. */
	FVector2D TreeToLocal(FVector2D TreePoint) const { return CurrentOffset + TreePoint * CurrentZoom; }

	/** Fades the tree in (new era). */
	void PlayEnter() { EnterTime = 0.f; }

	TFunction<void()> OnBackgroundClicked;
	TFunction<void()> OnViewChanged;
	TFunction<void(float)> OnAnimate;

	static constexpr float MinZoom = 0.4f;
	static constexpr float MaxZoom = 1.8f;

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	FVector2D Clamp(FVector2D Offset, float Zoom) const;
	void Apply();

	FVector2D CurrentOffset = FVector2D::ZeroVector;
	FVector2D TargetOffset = FVector2D::ZeroVector;
	float CurrentZoom = 1.f;
	float TargetZoom = 1.f;
	bool bDragging = false;
	bool bPendingFit = false;
	bool bPendingReadable = false;
	float DragDistance = 0.f;
	float EnterTime = 10.f;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> World;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> OverlayLayer;
};

/** The floating card next to a technology. Tells the tree when the mouse is on it, so it can stay open. */
UCLASS()
class ISLESOFASCENT_API UIoATechPopup : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Builds the card frame (call once); the tree fills Body. */
	void Setup();

	UVerticalBox* GetBody() const { return Body; }
	bool IsHovered() const { return bHovered; }

	TFunction<void(bool)> OnHoverChanged;

protected:
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	bool bHovered = false;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Body;
};

/**
 * K screen: the eras as tabs, and the era's technologies as a branching tree growing left to right, with the
 * branches (Ferramentas, Armas e caça, Vestuário, Construção, Bancadas, Materiais, Sobrevivência) stacked in the same
 * view. Drag to move, wheel to zoom at the cursor, search a technology by name. Hovering a technology shows a card
 * beside it (click to pin it and use its Desbloquear button); the chosen technology lights the path that leads to it.
 * Only the look lives here: unlocking, costs and prerequisites are the inventory component's.
 */
UCLASS()
class ISLESOFASCENT_API UIoATechTreeWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

public:
	virtual void SetOpen(bool bInOpen) override;
	virtual bool HandleEscape() override;

	/** Branch a recipe is drawn in (its TreeBranch, or worked out from the data). */
	static EIoATechBranch BranchOf(const UIoARecipeData* Recipe);

	/** Shows an era (1 = I). */
	UFUNCTION(BlueprintCallable, Category = "Tech Tree")
	void ShowEra(int32 InTier) { SwitchEra(InTier); }

	/** Types into the search field: goes to the first technology whose name contains Query. */
	UFUNCTION(BlueprintCallable, Category = "Tech Tree")
	void SearchTechnology(const FString& Query);

	/** Selects a technology and pins its card (as a click on it does). */
	UFUNCTION(BlueprintCallable, Category = "Tech Tree")
	void OpenTechnologyCard(UIoARecipeData* Recipe);

	/** Zooms the view in (Factor > 1) or out, around its middle. */
	UFUNCTION(BlueprintCallable, Category = "Tech Tree")
	void ZoomView(float Factor);

	UFUNCTION(BlueprintPure, Category = "Tech Tree")
	float GetViewZoom() const;

protected:
	virtual void BuildTree() override;
	virtual void Refresh() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	struct FEraView
	{
		FVector2D Offset;
		float Zoom = 1.f;
	};

	void BuildTabs();
	void BuildEra();
	void UpdateStates(bool bAnimateUnlocks);
	EIoATechState StateOf(const UIoARecipeData* Recipe) const;
	void Select(UIoARecipeData* Recipe);
	void CollectPath(const UIoARecipeData* Recipe, TSet<const UIoARecipeData*>& Out) const;
	void SwitchEra(int32 NewTier);
	void SaveEraView();

	void ShowPopup(UIoATechNode* Node, bool bPin);
	void HidePopup();
	void BuildPopup(UIoARecipeData* Recipe);
	void PlacePopup();

	void UpdateZoomText();
	void RunSearch(bool bNext);

	UFUNCTION()
	void HandleSearchChanged(const FText& NewText);

	UFUNCTION()
	void HandleSearchCommitted(const FText& NewText, ETextCommit::Type Method);

	int32 Tier = 1;
	int32 BuiltTier = 0;
	TWeakObjectPtr<UIoARecipeData> Selected;
	TMap<int32, FEraView> EraViews;
	TSet<TWeakObjectPtr<UIoARecipeData>> KnownUnlocked;
	TArray<TWeakObjectPtr<UIoARecipeData>> Matches;
	int32 MatchIndex = INDEX_NONE;

	TWeakObjectPtr<UIoATechNode> PopupNode;
	bool bPopupPinned = false;
	float PopupHideAt = -1.f;
	float Clock = 0.f;
	/** Actions[0..StaticActions) live as long as the screen; the tabs' and the popup's come after. */
	int32 StaticActions = 0;
	int32 TabActions = 0;

	UPROPERTY(Transient)
	TMap<TObjectPtr<UIoARecipeData>, TObjectPtr<UIoATechNode>> Nodes;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Points;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Tabs;

	UPROPERTY(Transient)
	TObjectPtr<UIoATechView> View;

	UPROPERTY(Transient)
	TObjectPtr<UIoATechLinks> Links;

	UPROPERTY(Transient)
	TObjectPtr<UIoATechPopup> Popup;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> LockedBanner;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LockedText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ZoomText;

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> Search;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SearchCount;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Empty;
};

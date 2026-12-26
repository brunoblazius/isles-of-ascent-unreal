#include "IoATechTreeWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "IoABed.h"
#include "IoABuildPiece.h"
#include "IoACraftingStation.h"
#include "IoAInventoryComponent.h"
#include "IoAPlaceableData.h"
#include "IoARainCollector.h"
#include "IoATechTree.h"
#include "IoAUIStyle.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/DrawElements.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"

namespace
{
	// Tree layout (tree units; the view zooms them).
	constexpr float ColumnStep = 222.f;
	constexpr float RowStep = UIoATechNode::Height + 26.f;
	constexpr float TreeLeft = 40.f;
	constexpr float LaneLabel = 40.f;
	constexpr float LaneGap = 34.f;
	constexpr int32 GridRows = 3;
	constexpr float CornerRadius = 14.f;

	const FLinearColor UnlockedFill(0.08f, 0.2f, 0.08f, 0.97f);
	const FLinearColor UnlockedEdge(0.55f, 0.62f, 0.32f, 1.f);
	const FLinearColor AvailableFill(0.27f, 0.2f, 0.06f, 0.97f);
	const FLinearColor LockedFill(0.05f, 0.07f, 0.06f, 0.96f);
	const FLinearColor LockedEdge(0.3f, 0.33f, 0.3f, 0.7f);
	const FLinearColor CheckGreen(0.3f, 0.75f, 0.32f, 1.f);
	const FLinearColor LinkLocked(0.42f, 0.45f, 0.4f, 0.45f);
	const FLinearColor MatchEdge(0.98f, 0.92f, 0.62f, 1.f);

	const EIoATechBranch BranchOrder[] = {EIoATechBranch::Tools, EIoATechBranch::Weapons, EIoATechBranch::Clothing, EIoATechBranch::Building,
		EIoATechBranch::Stations, EIoATechBranch::Materials, EIoATechBranch::Survival};

	const TCHAR* BranchName(EIoATechBranch Branch)
	{
		switch (Branch)
		{
		case EIoATechBranch::Tools: return TEXT("Ferramentas");
		case EIoATechBranch::Weapons: return TEXT("Armas e caça");
		case EIoATechBranch::Clothing: return TEXT("Vestuário e armaduras");
		case EIoATechBranch::Building: return TEXT("Construção");
		case EIoATechBranch::Stations: return TEXT("Bancadas e produção");
		case EIoATechBranch::Materials: return TEXT("Materiais");
		default: return TEXT("Sobrevivência");
		}
	}

	FString Folded(const FString& In)
	{
		// Lower case without accents, so "calca" finds "Calça".
		FString Out = In.ToLower();
		const TCHAR* From = TEXT("áàâãäéèêëíìîïóòôõöúùûüç");
		const TCHAR* To = TEXT("aaaaaeeeeiiiiooooouuuuc");
		for (int32 Index = 0; From[Index]; ++Index)
		{
			Out.ReplaceCharInline(From[Index], To[Index]);
		}
		return Out;
	}

	FText RecipeName(const UIoARecipeData* Recipe)
	{
		return Recipe && Recipe->Result ? Recipe->GetRecipeName() : FText::GetEmpty();
	}

	/** Polyline with rounded corners (quadratic arcs of up to CornerRadius). */
	TArray<FVector2D> Rounded(const TArray<FVector2D>& Corners)
	{
		TArray<FVector2D> Out;
		if (Corners.Num() < 3)
		{
			return Corners;
		}
		Out.Add(Corners[0]);
		for (int32 Index = 1; Index + 1 < Corners.Num(); ++Index)
		{
			const FVector2D Prev = Corners[Index - 1];
			const FVector2D Here = Corners[Index];
			const FVector2D Next = Corners[Index + 1];
			const float InLength = FVector2D::Distance(Prev, Here);
			const float OutLength = FVector2D::Distance(Here, Next);
			const float Radius = FMath::Min3(CornerRadius, InLength / 2.f, OutLength / 2.f);
			if (Radius < 1.f)
			{
				Out.Add(Here);
				continue;
			}
			const FVector2D A = Here + (Prev - Here).GetSafeNormal() * Radius;
			const FVector2D B = Here + (Next - Here).GetSafeNormal() * Radius;
			for (int32 Step = 0; Step <= 6; ++Step)
			{
				const float T = Step / 6.f;
				Out.Add(FMath::Square(1.f - T) * A + 2.f * (1.f - T) * T * Here + T * T * B);
			}
		}
		Out.Add(Corners.Last());
		return Out;
	}

	float PathLength(const TArray<FVector2D>& Points)
	{
		float Length = 0.f;
		for (int32 Index = 1; Index < Points.Num(); ++Index)
		{
			Length += FVector2D::Distance(Points[Index - 1], Points[Index]);
		}
		return Length;
	}

	/** The first Fraction of a polyline. */
	TArray<FVector2f> Partial(const TArray<FVector2D>& Points, float Length, float Fraction)
	{
		TArray<FVector2f> Out;
		float Left = Length * FMath::Clamp(Fraction, 0.f, 1.f);
		if (Points.IsEmpty())
		{
			return Out;
		}
		Out.Add(FVector2f(Points[0]));
		for (int32 Index = 1; Index < Points.Num() && Left > 0.f; ++Index)
		{
			const float Segment = FVector2D::Distance(Points[Index - 1], Points[Index]);
			if (Segment >= Left)
			{
				Out.Add(FVector2f(FMath::Lerp(Points[Index - 1], Points[Index], Left / FMath::Max(Segment, 0.001f))));
				break;
			}
			Out.Add(FVector2f(Points[Index]));
			Left -= Segment;
		}
		return Out;
	}

	UBorder* Line(UWidgetTree* Tree, const FLinearColor& Colour)
	{
		UBorder* Rule = Tree->ConstructWidget<UBorder>();
		Rule->SetBrushColor(Colour);
		Rule->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Rule;
	}

	UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Widget, FVector2D Position, FVector2D Size)
	{
		UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Widget);
		CanvasSlot->SetPosition(Position);
		CanvasSlot->SetSize(Size);
		return CanvasSlot;
	}

	/** Small round badge with a glyph (legend and node corner). */
	UBorder* MakeBadge(UWidgetTree* Tree, const FLinearColor& Fill, const FLinearColor& Edge, const FString& GlyphName, const FLinearColor& GlyphTint, float Size, UImage** OutGlyph = nullptr)
	{
		UBorder* Badge = Tree->ConstructWidget<UBorder>();
		Badge->SetBrush(IoAUI::RoundedBrush(Fill, Edge, Size / 2.f, 1.5f));
		Badge->SetPadding(FMargin(Size * 0.2f));
		Badge->SetHorizontalAlignment(HAlign_Center);
		Badge->SetVerticalAlignment(VAlign_Center);
		UImage* Glyph = IoAUI::MakeImage(Tree, GlyphName.IsEmpty() ? nullptr : IoAUI::Glyph(GlyphName), Size * 0.6f, GlyphTint);
		Badge->SetContent(Glyph);
		if (OutGlyph)
		{
			*OutGlyph = Glyph;
		}
		return Badge;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Node

void UIoATechNode::Setup(UIoARecipeData* InRecipe)
{
	Recipe = InRecipe;
	// User widgets made in code are not hit-testable themselves by default; the node takes the mouse (its parts do not).
	SetVisibility(ESlateVisibility::Visible);
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(Width);
	Size->SetHeightOverride(Height);
	WidgetTree->RootWidget = Size;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Column->SetVisibility(ESlateVisibility::HitTestInvisible);
	Size->AddChild(Column);

	UOverlay* Layers = WidgetTree->ConstructWidget<UOverlay>();
	Column->AddChildToVerticalBox(IoAUI::Sized(WidgetTree, Layers, Box, Box))->SetHorizontalAlignment(HAlign_Center);

	Glow = IoAUI::MakeImage(WidgetTree, LoadObject<UTexture2D>(nullptr, TEXT("/Game/IoA/UI/Glyphs/T_UI_Brilho.T_UI_Brilho"), nullptr, LOAD_NoWarn | LOAD_Quiet),
		Box, IoAUI::Gold * FLinearColor(1.f, 1.f, 1.f, 0.55f));
	Glow->SetRenderScale(FVector2D(1.9f));
	Glow->SetVisibility(ESlateVisibility::Hidden);
	UOverlaySlot* GlowSlot = Layers->AddChildToOverlay(Glow);
	GlowSlot->SetHorizontalAlignment(HAlign_Fill);
	GlowSlot->SetVerticalAlignment(VAlign_Fill);

	Square = WidgetTree->ConstructWidget<UBorder>();
	Square->SetHorizontalAlignment(HAlign_Center);
	Square->SetVerticalAlignment(VAlign_Center);
	UOverlaySlot* SquareSlot = Layers->AddChildToOverlay(Square);
	SquareSlot->SetHorizontalAlignment(HAlign_Fill);
	SquareSlot->SetVerticalAlignment(VAlign_Fill);
	Icon = IoAUI::MakeImage(WidgetTree, InRecipe ? IoAUI::ItemIcon(InRecipe->Result) : nullptr, Box * 0.7f);
	Square->SetContent(Icon);

	UImage* BadgeImage = nullptr;
	Badge = MakeBadge(WidgetTree, CheckGreen, FLinearColor::White, TEXT("Check"), FLinearColor::White, 30.f, &BadgeImage);
	BadgeGlyph = BadgeImage;
	UOverlaySlot* BadgeSlot = Layers->AddChildToOverlay(IoAUI::Sized(WidgetTree, Badge, 30.f, 30.f));
	BadgeSlot->SetHorizontalAlignment(HAlign_Right);
	BadgeSlot->SetVerticalAlignment(VAlign_Top);
	Badge->SetRenderTranslation(FVector2D(10.f, -10.f));

	Name = IoAUI::MakeText(WidgetTree, RecipeName(InRecipe), 17, true);
	Name->SetAutoWrapText(true);
	Name->SetJustification(ETextJustify::Center);
	Name->SetShadowOffset(FVector2D(1.f, 1.f));
	Name->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	UVerticalBoxSlot* NameSlot = Column->AddChildToVerticalBox(Name);
	NameSlot->SetHorizontalAlignment(HAlign_Center);
	NameSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

	SetRenderTransformPivot(FVector2D(0.5f, (Box / 2.f) / Height));
	Restyle();
}

void UIoATechNode::SetLook(EIoATechState InState, bool bInSelected, bool bInOnPath, bool bInMatch)
{
	if (State == InState && bSelected == bInSelected && bOnPath == bInOnPath && bMatch == bInMatch && Square)
	{
		return;
	}
	State = InState;
	bSelected = bInSelected;
	bOnPath = bInOnPath;
	bMatch = bInMatch;
	Restyle();
}

void UIoATechNode::Restyle()
{
	if (!Square)
	{
		return;
	}
	FLinearColor Fill = LockedFill;
	FLinearColor Edge = LockedEdge;
	float EdgeWidth = 1.5f;
	switch (State)
	{
	case EIoATechState::Unlocked: Fill = UnlockedFill; Edge = UnlockedEdge; break;
	case EIoATechState::Available: Fill = AvailableFill; Edge = IoAUI::Gold; EdgeWidth = 2.f; break;
	default: break;
	}
	if (bOnPath)
	{
		Edge = IoAUI::GoldBright;
		EdgeWidth = 2.5f;
	}
	if (bMatch)
	{
		Edge = MatchEdge;
		EdgeWidth = 3.f;
	}
	if (bHovered)
	{
		Edge = Edge * FLinearColor(1.25f, 1.25f, 1.25f, 1.f);
		EdgeWidth += 0.5f;
	}
	if (bSelected)
	{
		Edge = IoAUI::GoldBright;
		EdgeWidth = 3.5f;
	}
	Square->SetBrush(IoAUI::RoundedBrush(Fill, Edge, 12.f, EdgeWidth));
	Glow->SetVisibility(bSelected || bHovered ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	Glow->SetColorAndOpacity(IoAUI::Gold * FLinearColor(1.f, 1.f, 1.f, bSelected ? 0.55f : 0.25f));

	// Locked icons go grey through a small UI material; the others keep the item's own colours.
	UTexture2D* Texture = Recipe.IsValid() ? IoAUI::ItemIcon(Recipe->Result) : nullptr;
	FSlateBrush Brush;
	Brush.ImageSize = FVector2D(Box * 0.7f);
	if (State == EIoATechState::Locked)
	{
		if (!GreyIcon)
		{
			if (UMaterialInterface* Grey = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/IoA/UI/M_UI_IconeBloqueado.M_UI_IconeBloqueado"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				GreyIcon = UMaterialInstanceDynamic::Create(Grey, this);
				GreyIcon->SetTextureParameterValue(TEXT("Icon"), Texture);
			}
		}
		Brush.SetResourceObject(GreyIcon ? static_cast<UObject*>(GreyIcon) : static_cast<UObject*>(Texture));
		Icon->SetColorAndOpacity(GreyIcon ? FLinearColor::White : FLinearColor(0.45f, 0.45f, 0.45f, 0.7f));
	}
	else
	{
		Brush.SetResourceObject(Texture);
		Icon->SetColorAndOpacity(FLinearColor::White);
	}
	Icon->SetBrush(Brush);

	switch (State)
	{
	case EIoATechState::Unlocked:
		Badge->SetVisibility(ESlateVisibility::HitTestInvisible);
		Badge->SetBrush(IoAUI::RoundedBrush(CheckGreen, FLinearColor(0.85f, 1.f, 0.8f, 1.f), 15.f, 1.5f));
		BadgeGlyph->SetBrushFromTexture(IoAUI::Glyph(TEXT("Check")));
		BadgeGlyph->SetDesiredSizeOverride(FVector2D(18.f));
		BadgeGlyph->SetColorAndOpacity(FLinearColor::White);
		break;
	case EIoATechState::Locked:
		Badge->SetVisibility(ESlateVisibility::HitTestInvisible);
		Badge->SetBrush(IoAUI::RoundedBrush(FLinearColor(0.08f, 0.09f, 0.08f, 1.f), LockedEdge, 15.f, 1.5f));
		BadgeGlyph->SetBrushFromTexture(IoAUI::Glyph(TEXT("Cadeado")));
		BadgeGlyph->SetDesiredSizeOverride(FVector2D(16.f));
		BadgeGlyph->SetColorAndOpacity(IoAUI::TextDim);
		break;
	default:
		Badge->SetVisibility(ESlateVisibility::Hidden);
		break;
	}
	Name->SetColorAndOpacity(FSlateColor(State == EIoATechState::Locked && !bSelected ? IoAUI::TextDim : IoAUI::Text));
}

void UIoATechNode::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	bHovered = true;
	Restyle();
	if (OnHovered)
	{
		OnHovered(this);
	}
}

void UIoATechNode::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	bHovered = false;
	Restyle();
	if (OnUnhovered)
	{
		OnUnhovered(this);
	}
}

FReply UIoATechNode::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Handled here so a click on a technology never starts dragging the tree.
	return InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? FReply::Handled() : FReply::Unhandled();
}

FReply UIoATechNode::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		if (OnClicked)
		{
			OnClicked(this);
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

// ---------------------------------------------------------------------------------------------------------------
// Links

int32 UIoATechLinks::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FPaintGeometry Paint = AllottedGeometry.ToPaintGeometry();
	auto Draw = [&](const TArray<FVector2f>& Points, const FLinearColor& Colour, float Thickness)
	{
		if (Points.Num() >= 2)
		{
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Paint, Points, ESlateDrawEffect::None, Colour, true, Thickness);
		}
	};
	auto Arrow = [&](const TArray<FVector2D>& Points, const FLinearColor& Colour, float Thickness)
	{
		if (Points.Num() < 2)
		{
			return;
		}
		const FVector2D Tip = Points.Last();
		const FVector2D Dir = (Tip - Points[Points.Num() - 2]).GetSafeNormal();
		const FVector2D Side(-Dir.Y, Dir.X);
		Draw({FVector2f(Tip - Dir * 9.f + Side * 6.f), FVector2f(Tip), FVector2f(Tip - Dir * 9.f - Side * 6.f)}, Colour, Thickness);
	};
	// Locked first, then open, then the chosen path on top.
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		for (const FIoATechLink& Link : Links)
		{
			const int32 LinkPass = Link.bHighlighted ? 2 : Link.bOpen ? 1 : 0;
			if (LinkPass != Pass)
			{
				continue;
			}
			TArray<FVector2f> All;
			for (const FVector2D& Point : Link.Points)
			{
				All.Add(FVector2f(Point));
			}
			if (Pass == 0)
			{
				Draw(All, LinkLocked, 2.f);
				Arrow(Link.Points, LinkLocked, 2.f);
				continue;
			}
			const FLinearColor Colour = Pass == 2 ? IoAUI::GoldBright : IoAUI::Gold * FLinearColor(1.f, 1.f, 1.f, 0.85f);
			const float Thickness = Pass == 2 ? 3.5f : 2.5f;
			if (Link.Reveal < 1.f)
			{
				// A path that just opened lights up from its start.
				Draw(All, LinkLocked, 2.f);
				Draw(Partial(Link.Points, Link.Length, Link.Reveal), Colour, Thickness);
				continue;
			}
			Draw(All, Colour, Thickness);
			Arrow(Link.Points, Colour, Thickness);
		}
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
}

// ---------------------------------------------------------------------------------------------------------------
// View

void UIoATechView::Setup()
{
	SetVisibility(ESlateVisibility::Visible);
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	Root->SetClipping(EWidgetClipping::ClipToBounds);
	WidgetTree->RootWidget = Root;

	UBorder* Back = WidgetTree->ConstructWidget<UBorder>();
	Back->SetBrush(IoAUI::RoundedBrush(FLinearColor(0.012f, 0.03f, 0.016f, 0.75f), IoAUI::GoldDim * FLinearColor(1.f, 1.f, 1.f, 0.45f), 12.f, 1.f));
	UOverlaySlot* BackSlot = Root->AddChildToOverlay(Back);
	BackSlot->SetHorizontalAlignment(HAlign_Fill);
	BackSlot->SetVerticalAlignment(VAlign_Fill);

	// Very faint topographic lines, tiled.
	UImage* Topo = WidgetTree->ConstructWidget<UImage>();
	FSlateBrush TopoBrush;
	TopoBrush.SetResourceObject(LoadObject<UTexture2D>(nullptr, TEXT("/Game/IoA/UI/Glyphs/T_UI_Topografia.T_UI_Topografia"), nullptr, LOAD_NoWarn | LOAD_Quiet));
	TopoBrush.ImageSize = FVector2D(640.f);
	TopoBrush.Tiling = ESlateBrushTileType::Both;
	Topo->SetBrush(TopoBrush);
	Topo->SetColorAndOpacity(FLinearColor(0.75f, 0.8f, 0.55f, 0.045f));
	Topo->SetVisibility(ESlateVisibility::HitTestInvisible);
	UOverlaySlot* TopoSlot = Root->AddChildToOverlay(Topo);
	TopoSlot->SetHorizontalAlignment(HAlign_Fill);
	TopoSlot->SetVerticalAlignment(VAlign_Fill);

	World = WidgetTree->ConstructWidget<UCanvasPanel>();
	World->SetRenderTransformPivot(FVector2D::ZeroVector);
	World->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	UOverlaySlot* WorldSlot = Root->AddChildToOverlay(World);
	WorldSlot->SetHorizontalAlignment(HAlign_Fill);
	WorldSlot->SetVerticalAlignment(VAlign_Fill);

	OverlayLayer = WidgetTree->ConstructWidget<UCanvasPanel>();
	OverlayLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	UOverlaySlot* OverlaySlot = Root->AddChildToOverlay(OverlayLayer);
	OverlaySlot->SetHorizontalAlignment(HAlign_Fill);
	OverlaySlot->SetVerticalAlignment(VAlign_Fill);
	Apply();
}

FVector2D UIoATechView::GetViewSize() const
{
	return GetCachedGeometry().GetLocalSize();
}

FVector2D UIoATechView::Clamp(FVector2D Offset, float Zoom) const
{
	// Some of the tree always stays in view.
	const FVector2D View = GetViewSize();
	if (View.X < 10.f)
	{
		return Offset;
	}
	const FVector2D Margin(FMath::Min(220.f, View.X * 0.3f), FMath::Min(160.f, View.Y * 0.3f));
	const FVector2D Size = ContentSize * Zoom;
	return FVector2D(FMath::Clamp(Offset.X, Margin.X - Size.X, View.X - Margin.X), FMath::Clamp(Offset.Y, Margin.Y - Size.Y, View.Y - Margin.Y));
}

void UIoATechView::SetView(FVector2D Offset, float Zoom, bool bInstant)
{
	TargetZoom = FMath::Clamp(Zoom, MinZoom, MaxZoom);
	TargetOffset = Clamp(Offset, TargetZoom);
	if (bInstant)
	{
		CurrentZoom = TargetZoom;
		CurrentOffset = TargetOffset;
		Apply();
	}
	if (OnViewChanged)
	{
		OnViewChanged();
	}
}

void UIoATechView::ZoomBy(float Factor, TOptional<FVector2D> AroundLocal)
{
	const FVector2D Around = AroundLocal.IsSet() ? AroundLocal.GetValue() : GetViewSize() / 2.f;
	const float NewZoom = FMath::Clamp(TargetZoom * Factor, MinZoom, MaxZoom);
	// The tree point under the cursor stays under it.
	const FVector2D TreePoint = (Around - TargetOffset) / TargetZoom;
	SetView(Around - TreePoint * NewZoom, NewZoom, false);
}

void UIoATechView::Fit(bool bInstant, bool bReadable)
{
	const FVector2D View = GetViewSize();
	if (View.X < 10.f)
	{
		bPendingFit = true;  // laid out on the next tick
		bPendingReadable = bReadable;
		return;
	}
	bPendingFit = false;
	const float Zoom = bReadable ? FMath::Clamp((View.X - 60.f) / ContentSize.X, 0.8f, 1.f)
		: FMath::Clamp(FMath::Min((View.X - 60.f) / ContentSize.X, (View.Y - 60.f) / ContentSize.Y), MinZoom, 1.f);
	FVector2D Offset = (View - ContentSize * Zoom) / 2.f;
	if (ContentSize.Y * Zoom > View.Y - 40.f)
	{
		Offset.Y = 24.f;
	}
	if (ContentSize.X * Zoom > View.X - 40.f)
	{
		Offset.X = 24.f;
	}
	SetView(Offset, Zoom, bInstant);
}

void UIoATechView::CenterOn(FVector2D TreePoint, bool bInstant)
{
	SetView(GetViewSize() / 2.f - TreePoint * TargetZoom, TargetZoom, bInstant);
}

void UIoATechView::Apply()
{
	if (World)
	{
		FWidgetTransform Transform;
		Transform.Translation = CurrentOffset;
		Transform.Scale = FVector2D(CurrentZoom);
		World->SetRenderTransform(Transform);
	}
}

void UIoATechView::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bPendingFit && MyGeometry.GetLocalSize().X > 10.f)
	{
		Fit(true, bPendingReadable);
	}
	// Glides towards the target view; does nothing once there.
	if (!CurrentOffset.Equals(TargetOffset, 0.05f) || !FMath::IsNearlyEqual(CurrentZoom, TargetZoom, 0.0005f))
	{
		const float Alpha = 1.f - FMath::Exp(-16.f * InDeltaTime);
		CurrentZoom = FMath::Lerp(CurrentZoom, TargetZoom, Alpha);
		CurrentOffset = FMath::Lerp(CurrentOffset, TargetOffset, Alpha);
		Apply();
	}
	if (EnterTime < 0.35f && World)
	{
		EnterTime += InDeltaTime;
		const float T = FMath::Clamp(EnterTime / 0.3f, 0.f, 1.f);
		World->SetRenderOpacity(T);
	}
	if (OnAnimate)
	{
		OnAnimate(InDeltaTime);
	}
}

FReply UIoATechView::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDragging = true;
		DragDistance = 0.f;
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return FReply::Unhandled();
}

FReply UIoATechView::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && bDragging)
	{
		bDragging = false;
		if (DragDistance < 4.f && OnBackgroundClicked)
		{
			OnBackgroundClicked();
		}
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Unhandled();
}

FReply UIoATechView::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bDragging)
	{
		return FReply::Unhandled();
	}
	const FVector2D Delta = InMouseEvent.GetCursorDelta() / FMath::Max(InGeometry.Scale, 0.01f);
	DragDistance += Delta.Size();
	TargetOffset = Clamp(TargetOffset + Delta, TargetZoom);
	CurrentOffset = TargetOffset;
	CurrentZoom = TargetZoom;
	Apply();
	return FReply::Handled();
}

FReply UIoATechView::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	ZoomBy(InMouseEvent.GetWheelDelta() > 0.f ? 1.12f : 1.f / 1.12f, TOptional<FVector2D>(FVector2D(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()))));
	return FReply::Handled();
}

// ---------------------------------------------------------------------------------------------------------------
// Popup

void UIoATechPopup::Setup()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	UBorder* Card = WidgetTree->ConstructWidget<UBorder>();
	Card->SetBrush(IoAUI::RoundedBrush(FLinearColor(0.012f, 0.03f, 0.016f, 0.985f), IoAUI::Gold, 12.f, 1.6f));
	Card->SetPadding(FMargin(20.f, 16.f));
	WidgetTree->RootWidget = IoAUI::Sized(WidgetTree, Card, 390.f, 0.f);
	Body = WidgetTree->ConstructWidget<UVerticalBox>();
	Card->SetContent(Body);
}

void UIoATechPopup::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	bHovered = true;
	if (OnHoverChanged)
	{
		OnHoverChanged(true);
	}
}

void UIoATechPopup::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	bHovered = false;
	if (OnHoverChanged)
	{
		OnHoverChanged(false);
	}
}

FReply UIoATechPopup::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Clicks on the card never reach the tree behind it.
	return FReply::Handled();
}

// ---------------------------------------------------------------------------------------------------------------
// Screen

EIoATechBranch UIoATechTreeWidget::BranchOf(const UIoARecipeData* Recipe)
{
	if (!Recipe)
	{
		return EIoATechBranch::Materials;
	}
	if (Recipe->TreeBranch != EIoATechBranch::Auto)
	{
		return Recipe->TreeBranch;
	}
	const UIoAItemData* Result = Recipe->Result;
	const UIoAPlaceableData* Placeable = Recipe->Placeable ? Recipe->Placeable.Get()
		: Result && Result->PlaceRecipe ? Result->PlaceRecipe->Placeable.Get() : nullptr;
	if (Placeable)
	{
		const UClass* Piece = Placeable->PieceClass.Get();
		if (Placeable->Boat || (Piece && (Piece->IsChildOf(AIoABed::StaticClass()) || Piece->IsChildOf(AIoARainCollector::StaticClass()))))
		{
			return EIoATechBranch::Survival;
		}
		if (Piece && Piece->IsChildOf(AIoACraftingStation::StaticClass()))
		{
			return EIoATechBranch::Stations;
		}
		return EIoATechBranch::Building;
	}
	if (Result && Result->IsConsumable())
	{
		return EIoATechBranch::Survival;
	}
	switch (Recipe->TreeSection)
	{
	case EIoAItemCategory::Clothing: return EIoATechBranch::Clothing;
	case EIoAItemCategory::Building: return EIoATechBranch::Building;
	case EIoAItemCategory::Material: return EIoATechBranch::Materials;
	default: return Result && Result->AmmoItem ? EIoATechBranch::Weapons : EIoATechBranch::Tools;
	}
}

void UIoATechTreeWidget::BuildTree()
{
	UVerticalBox* Screen = nullptr;
	UHorizontalBox* HeaderExtra = nullptr;
	UWidget* Frame = IoAUI::MakeFrame(WidgetTree, FText::FromString(TEXT("Árvore de Evolução")), TEXT("Folha"), FText::FromString(TEXT("F")), Screen, &HeaderExtra);
	SetScreenFrame(Frame, true);

	// Knowledge beside the title line: ★ Conhecimento 565 |
	HeaderExtra->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(TEXT("Estrela")), 26.f, IoAUI::GoldBright))->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* LabelSlot = HeaderExtra->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Conhecimento")), 21, false, IoAUI::Gold));
	LabelSlot->SetPadding(FMargin(10.f, 0.f, 8.f, 0.f));
	LabelSlot->SetVerticalAlignment(VAlign_Center);
	Points = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 22, true, IoAUI::GoldBright);
	HeaderExtra->AddChildToHorizontalBox(Points)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* BarSlot = HeaderExtra->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, IoAUI::MakeDivider(WidgetTree, true, 0.6f), 0.f, 32.f));
	BarSlot->SetPadding(FMargin(20.f, 0.f, 0.f, 0.f));
	BarSlot->SetVerticalAlignment(VAlign_Center);

	// Eras and the search field.
	UHorizontalBox* TabRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	Screen->AddChildToVerticalBox(TabRow);
	Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
	UHorizontalBoxSlot* TabsSlot = TabRow->AddChildToHorizontalBox(Tabs);
	TabsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TabsSlot->SetVerticalAlignment(VAlign_Bottom);

	UBorder* SearchBack = WidgetTree->ConstructWidget<UBorder>();
	SearchBack->SetBrush(IoAUI::RoundedBrush(IoAUI::CellFill, IoAUI::GoldDim, 10.f, 1.2f));
	SearchBack->SetPadding(FMargin(12.f, 2.f, 8.f, 2.f));
	UHorizontalBox* SearchRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	SearchBack->SetContent(SearchRow);
	SearchRow->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(TEXT("Lupa")), 22.f, IoAUI::TextDim))->SetVerticalAlignment(VAlign_Center);
	Search = WidgetTree->ConstructWidget<UEditableTextBox>();
	FEditableTextBoxStyle SearchStyle = Search->GetWidgetStyle();
	const FSlateBrush Clear = IoAUI::RoundedBrush(FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.f, 0.f, 0.f, 0.f), 4.f, 0.f);
	SearchStyle.SetBackgroundImageNormal(Clear);
	SearchStyle.SetBackgroundImageHovered(Clear);
	SearchStyle.SetBackgroundImageFocused(Clear);
	SearchStyle.SetBackgroundImageReadOnly(Clear);
	SearchStyle.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 17));
	SearchStyle.SetForegroundColor(FSlateColor(IoAUI::Text));
	SearchStyle.SetFocusedForegroundColor(FSlateColor(IoAUI::Text));
	Search->SetWidgetStyle(SearchStyle);
	Search->SetHintText(FText::FromString(TEXT("Buscar tecnologia")));
	Search->OnTextChanged.AddDynamic(this, &UIoATechTreeWidget::HandleSearchChanged);
	Search->OnTextCommitted.AddDynamic(this, &UIoATechTreeWidget::HandleSearchCommitted);
	UHorizontalBoxSlot* FieldSlot = SearchRow->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, Search, 230.f, 0.f));
	FieldSlot->SetVerticalAlignment(VAlign_Center);
	FieldSlot->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	SearchCount = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 15, false, IoAUI::TextDim);
	SearchRow->AddChildToHorizontalBox(SearchCount)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* SearchSlot = TabRow->AddChildToHorizontalBox(SearchBack);
	SearchSlot->SetVerticalAlignment(VAlign_Center);
	SearchSlot->SetPadding(FMargin(24.f, 0.f, 0.f, 6.f));
	Screen->AddChildToVerticalBox(IoAUI::MakeDivider(WidgetTree, false, 0.35f))->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));

	// The tree.
	View = CreateWidget<UIoATechView>(this, UIoATechView::StaticClass());
	View->Setup();
	Screen->AddChildToVerticalBox(View)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	Links = CreateWidget<UIoATechLinks>(this, UIoATechLinks::StaticClass());
	Links->SetVisibility(ESlateVisibility::HitTestInvisible);
	View->OnBackgroundClicked = [this] { HidePopup(); };
	View->OnViewChanged = [this] { UpdateZoomText(); };

	Popup = CreateWidget<UIoATechPopup>(this, UIoATechPopup::StaticClass());
	Popup->Setup();
	Popup->SetVisibility(ESlateVisibility::Collapsed);
	UCanvasPanelSlot* PopupSlot = View->GetOverlayLayer()->AddChildToCanvas(Popup);
	PopupSlot->SetAutoSize(true);
	Popup->OnHoverChanged = [this](bool bIn)
	{
		if (!bIn && !bPopupPinned)
		{
			PopupHideAt = Clock + 0.3f;
		}
	};

	// Locked era: a note over the greyed tree.
	UBorder* Banner = WidgetTree->ConstructWidget<UBorder>();
	Banner->SetBrush(IoAUI::RoundedBrush(FLinearColor(0.02f, 0.035f, 0.025f, 0.94f), IoAUI::GoldDim, 12.f, 1.2f));
	Banner->SetPadding(FMargin(22.f, 12.f));
	UHorizontalBox* BannerRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	Banner->SetContent(BannerRow);
	BannerRow->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(TEXT("Cadeado")), 30.f, IoAUI::Gold))->SetVerticalAlignment(VAlign_Center);
	LockedText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 18, false, IoAUI::Text);
	LockedText->SetAutoWrapText(true);
	UHorizontalBoxSlot* LockedSlot = BannerRow->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, LockedText, 620.f, 0.f));
	LockedSlot->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));
	LockedSlot->SetVerticalAlignment(VAlign_Center);
	LockedBanner = Banner;
	UCanvasPanelSlot* BannerSlot = View->GetOverlayLayer()->AddChildToCanvas(Banner);
	BannerSlot->SetAnchors(FAnchors(0.5f, 0.f));
	BannerSlot->SetAlignment(FVector2D(0.5f, 0.f));
	BannerSlot->SetPosition(FVector2D(0.f, 18.f));
	BannerSlot->SetAutoSize(true);
	Banner->SetVisibility(ESlateVisibility::Collapsed);

	Empty = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Nenhuma tecnologia nesta era ainda")), 20, false, IoAUI::TextDim);
	UCanvasPanelSlot* EmptySlot = View->GetOverlayLayer()->AddChildToCanvas(Empty);
	EmptySlot->SetAnchors(FAnchors(0.5f, 0.5f));
	EmptySlot->SetAlignment(FVector2D(0.5f, 0.5f));
	EmptySlot->SetAutoSize(true);
	Empty->SetVisibility(ESlateVisibility::Collapsed);

	// Footer: legend on the left, view controls on the right.
	Screen->AddChildToVerticalBox(IoAUI::MakeDivider(WidgetTree, false, 0.35f))->SetPadding(FMargin(0.f, 14.f, 0.f, 10.f));
	UHorizontalBox* Footer = WidgetTree->ConstructWidget<UHorizontalBox>();
	Screen->AddChildToVerticalBox(Footer);
	auto Legend = [this, Footer](UWidget* Mark, const TCHAR* Label, bool bFirst)
	{
		UHorizontalBoxSlot* MarkSlot = Footer->AddChildToHorizontalBox(Mark);
		MarkSlot->SetVerticalAlignment(VAlign_Center);
		MarkSlot->SetPadding(FMargin(bFirst ? 8.f : 34.f, 0.f, 0.f, 0.f));
		UHorizontalBoxSlot* TextSlot = Footer->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, FText::FromString(Label), 18));
		TextSlot->SetVerticalAlignment(VAlign_Center);
		TextSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	};
	Legend(IoAUI::Sized(WidgetTree, MakeBadge(WidgetTree, CheckGreen, FLinearColor(0.85f, 1.f, 0.8f, 1.f), TEXT("Check"), FLinearColor::White, 26.f), 26.f, 26.f), TEXT("Desbloqueado"), true);
	UBorder* Ring = WidgetTree->ConstructWidget<UBorder>();
	Ring->SetBrush(IoAUI::RoundedBrush(AvailableFill, IoAUI::Gold, 13.f, 2.f));
	Legend(IoAUI::Sized(WidgetTree, Ring, 26.f, 26.f), TEXT("Disponível"), false);
	Legend(IoAUI::Sized(WidgetTree, MakeBadge(WidgetTree, FLinearColor(0.08f, 0.09f, 0.08f, 1.f), LockedEdge, TEXT("Cadeado"), IoAUI::TextDim, 26.f), 26.f, 26.f), TEXT("Bloqueado"), false);

	UHorizontalBoxSlot* Spacer = Footer->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USizeBox>());
	Spacer->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	auto Bar = [this, Footer]
	{
		UHorizontalBoxSlot* BarCell = Footer->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, IoAUI::MakeDivider(WidgetTree, true, 0.6f), 0.f, 28.f));
		BarCell->SetVerticalAlignment(VAlign_Center);
		BarCell->SetPadding(FMargin(22.f, 0.f));
	};
	auto IconButton = [this, Footer](const TCHAR* GlyphName, TFunction<void()> Run)
	{
		UButton* Button = IoAUI::MakeButton(WidgetTree);
		Button->SetContent(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(GlyphName), 20.f, IoAUI::Text));
		OnClick(Button, MoveTemp(Run));
		Footer->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, Button, 46.f, 40.f))->SetVerticalAlignment(VAlign_Center);
	};
	Footer->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(TEXT("Mouse")), 26.f, IoAUI::Text))->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* DragSlot = Footer->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Arrastar · Roda: zoom")), 18));
	DragSlot->SetVerticalAlignment(VAlign_Center);
	DragSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	Bar();
	IconButton(TEXT("Menos"), [this] { View->ZoomBy(1.f / 1.2f); });
	ZoomText = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("100%")), 19, true);
	ZoomText->SetJustification(ETextJustify::Center);
	Footer->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, ZoomText, 82.f, 0.f))->SetVerticalAlignment(VAlign_Center);
	IconButton(TEXT("Mais"), [this] { View->ZoomBy(1.2f); });
	Bar();
	IconButton(TEXT("Centralizar"), [this] { View->Fit(false); });
	StaticActions = Actions.Num();
	TabActions = StaticActions;

	View->OnAnimate = [this](float DeltaTime)
	{
		// Hover / unlock scale of the nodes and paths lighting up: only while something is moving.
		for (const TPair<TObjectPtr<UIoARecipeData>, TObjectPtr<UIoATechNode>>& Pair : Nodes)
		{
			UIoATechNode* Node = Pair.Value;
			if (Node && !FMath::IsNearlyEqual(Node->Scale, Node->TargetScale, 0.001f))
			{
				Node->Scale = FMath::FInterpTo(Node->Scale, Node->TargetScale, DeltaTime, 12.f);
				Node->SetRenderScale(FVector2D(Node->Scale));
			}
		}
		for (FIoATechLink& Link : Links->Links)
		{
			if (Link.Reveal < 1.f)
			{
				Link.Reveal = FMath::Min(1.f, Link.Reveal + DeltaTime / 0.7f);
			}
		}
	};
}

void UIoATechTreeWidget::SetOpen(bool bInOpen)
{
	if (!bInOpen)
	{
		HidePopup();
		SaveEraView();
	}
	Super::SetOpen(bInOpen);
}

bool UIoATechTreeWidget::HandleEscape()
{
	if (Popup && Popup->GetVisibility() != ESlateVisibility::Collapsed)
	{
		HidePopup();
		return true;
	}
	return false;
}

EIoATechState UIoATechTreeWidget::StateOf(const UIoARecipeData* Recipe) const
{
	const UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Inv || !Recipe)
	{
		return EIoATechState::Locked;
	}
	if (Inv->IsRecipeUnlocked(Recipe))
	{
		return EIoATechState::Unlocked;
	}
	if (!Inv->IsTierUnlocked(Recipe->Tier))
	{
		return EIoATechState::Locked;
	}
	for (const UIoARecipeData* Required : Recipe->Prerequisites)
	{
		if (Required && !Inv->IsRecipeUnlocked(Required))
		{
			return EIoATechState::Locked;
		}
	}
	return EIoATechState::Available;
}

void UIoATechTreeWidget::CollectPath(const UIoARecipeData* Recipe, TSet<const UIoARecipeData*>& Out) const
{
	if (!Recipe || Out.Contains(Recipe))
	{
		return;
	}
	Out.Add(Recipe);
	for (const UIoARecipeData* Required : Recipe->Prerequisites)
	{
		CollectPath(Required, Out);
	}
}

void UIoATechTreeWidget::Refresh()
{
	const UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Inv || !View || !Inv->TechTree)
	{
		return;
	}
	Points->SetText(FText::AsNumber(Inv->GetKnowledgePoints()));
	BuildTabs();
	if (BuiltTier != Tier)
	{
		BuildEra();
	}
	else
	{
		UpdateStates(true);
	}
	if (PopupNode.IsValid() && Popup->GetVisibility() != ESlateVisibility::Collapsed)
	{
		BuildPopup(PopupNode->GetRecipe());
	}
}

void UIoATechTreeWidget::BuildTabs()
{
	const UIoAInventoryComponent* Inv = Inventory.Get();
	Actions.SetNum(StaticActions);
	Tabs->ClearChildren();
	const TArray<FIoATechTier>& Tiers = Inv->TechTree->Tiers;
	for (int32 Index = 0; Index < Tiers.Num(); ++Index)
	{
		const int32 TabTier = Index + 1;
		const bool bActive = TabTier == Tier;
		const bool bLocked = !Inv->IsTierUnlocked(TabTier);
		UButton* Button = IoAUI::MakeTab(WidgetTree, FText::GetEmpty(), false);
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		Button->SetContent(Column);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Column->AddChildToVerticalBox(Row)->SetHorizontalAlignment(HAlign_Center);
		if (bLocked)
		{
			UHorizontalBoxSlot* LockSlot = Row->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(TEXT("Cadeado")), 18.f, IoAUI::TextDim));
			LockSlot->SetVerticalAlignment(VAlign_Center);
			LockSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		}
		const FLinearColor Colour = bActive ? IoAUI::GoldBright : bLocked ? IoAUI::TextDim : IoAUI::Text;
		Row->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, Tiers[Index].Numeral, 23, true, Colour))->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, Tiers[Index].Name, 23, bActive, Colour));
		NameSlot->SetVerticalAlignment(VAlign_Center);
		NameSlot->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
		UBorder* Underline = Line(WidgetTree, bActive ? IoAUI::Gold : FLinearColor(0.f, 0.f, 0.f, 0.f));
		Underline->SetPadding(FMargin(0.f, 1.5f));
		UVerticalBoxSlot* UnderSlot = Column->AddChildToVerticalBox(IoAUI::Sized(WidgetTree, Underline, 300.f, 3.f));
		UnderSlot->SetHorizontalAlignment(HAlign_Center);
		UnderSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
		OnClick(Button, [this, TabTier] { SwitchEra(TabTier); });
		UHorizontalBoxSlot* TabSlot = Tabs->AddChildToHorizontalBox(Button);
		TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	TabActions = Actions.Num();
}

void UIoATechTreeWidget::SaveEraView()
{
	if (View && BuiltTier == Tier && BuiltTier > 0)
	{
		EraViews.Add(Tier, {View->GetOffset(), View->GetZoom()});
	}
}

void UIoATechTreeWidget::SwitchEra(int32 NewTier)
{
	if (NewTier == Tier && BuiltTier == Tier)
	{
		return;
	}
	SaveEraView();
	Tier = NewTier;
	HidePopup();
	BuildTabs();
	BuildEra();
	View->PlayEnter();
}

void UIoATechTreeWidget::BuildEra()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	UCanvasPanel* World = View->GetTreeCanvas();
	World->ClearChildren();
	Nodes.Reset();
	Links->Links.Reset();
	BuiltTier = Tier;
	KnownUnlocked.Reset();

	TArray<UIoARecipeData*> Recipes;
	for (UIoARecipeData* Recipe : Inv->TechTree->Recipes)
	{
		if (Recipe && Recipe->Result && Recipe->Tier == Tier)
		{
			Recipes.Add(Recipe);
		}
	}
	Recipes.Sort([](const UIoARecipeData& A, const UIoARecipeData& B) { return RecipeName(&A).ToString() < RecipeName(&B).ToString(); });
	Empty->SetVisibility(Recipes.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	const bool bTierLocked = !Inv->IsTierUnlocked(Tier);
	LockedBanner->SetVisibility(bTierLocked && !Recipes.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (Inv->TechTree->Tiers.IsValidIndex(Tier - 1))
	{
		LockedText->SetText(Inv->TechTree->Tiers[Tier - 1].LockedHint);
	}

	TSet<UIoARecipeData*> InEra(Recipes);
	TMap<UIoARecipeData*, EIoATechBranch> Branch;
	for (UIoARecipeData* Recipe : Recipes)
	{
		Branch.Add(Recipe, BranchOf(Recipe));
	}

	// Inside a branch each technology hangs from its nearest prerequisite in the same branch; the rest are roots.
	TMap<UIoARecipeData*, int32> Depth;
	TFunction<int32(UIoARecipeData*)> DepthOf = [&](UIoARecipeData* Recipe) -> int32
	{
		if (const int32* Known = Depth.Find(Recipe))
		{
			return *Known;
		}
		Depth.Add(Recipe, 0);  // guards against cycles in hand-edited data
		int32 Value = 0;
		for (UIoARecipeData* Required : Recipe->Prerequisites)
		{
			if (Required && InEra.Contains(Required))
			{
				Value = FMath::Max(Value, DepthOf(Required) + 1);
			}
		}
		Depth.Add(Recipe, Value);
		return Value;
	};
	TMap<UIoARecipeData*, TArray<UIoARecipeData*>> Children;
	TMap<UIoARecipeData*, UIoARecipeData*> Parent;
	for (UIoARecipeData* Recipe : Recipes)
	{
		UIoARecipeData* Best = nullptr;
		for (UIoARecipeData* Required : Recipe->Prerequisites)
		{
			if (Required && InEra.Contains(Required) && Branch[Required] == Branch[Recipe] && (!Best || DepthOf(Required) > DepthOf(Best)))
			{
				Best = Required;
			}
		}
		if (Best)
		{
			Parent.Add(Recipe, Best);
			Children.FindOrAdd(Best).Add(Recipe);
		}
	}
	auto ByDepthThenName = [&](UIoARecipeData& A, UIoARecipeData& B)
	{
		const bool bALeaf = !Children.Contains(&A);
		const bool bBLeaf = !Children.Contains(&B);
		if (bALeaf != bBLeaf)
		{
			return !bALeaf;  // chains first, so the main line stays straight
		}
		return DepthOf(&A) != DepthOf(&B) ? DepthOf(&A) < DepthOf(&B) : RecipeName(&A).ToString() < RecipeName(&B).ToString();
	};

	// Rows: a parent sits on its first child's row; leaves of a wide fan share columns, three to a column.
	TMap<UIoARecipeData*, int32> Row;
	TMap<UIoARecipeData*, int32> Shift;
	int32 NextRow = 0;
	TFunction<void(UIoARecipeData*)> Assign = [&](UIoARecipeData* Recipe)
	{
		TArray<UIoARecipeData*>* Kids = Children.Find(Recipe);
		if (!Kids || Kids->IsEmpty())
		{
			Row.Add(Recipe, NextRow++);
			return;
		}
		Kids->Sort(ByDepthThenName);
		TArray<UIoARecipeData*> Leaves;
		bool bFirst = true;
		for (UIoARecipeData* Kid : *Kids)
		{
			if (Children.Contains(Kid))
			{
				Assign(Kid);
				if (bFirst)
				{
					Row.Add(Recipe, Row[Kid]);
					bFirst = false;
				}
			}
			else
			{
				Leaves.Add(Kid);
			}
		}
		if (!Leaves.IsEmpty())
		{
			const int32 Rows = Leaves.Num() > GridRows ? GridRows : Leaves.Num();
			const int32 Base = NextRow;
			for (int32 Index = 0; Index < Leaves.Num(); ++Index)
			{
				Row.Add(Leaves[Index], Base + Index % Rows);
				Shift.Add(Leaves[Index], Index / Rows);
			}
			NextRow = Base + Rows;
			if (bFirst)
			{
				Row.Add(Recipe, Base);
			}
		}
	};

	// The rows of every lane come first: they decide which leaves of a wide fan move to a further column.
	TMap<EIoATechBranch, int32> LaneRows;
	for (const EIoATechBranch LaneBranch : BranchOrder)
	{
		TArray<UIoARecipeData*> Roots;
		for (UIoARecipeData* Recipe : Recipes)
		{
			if (Branch[Recipe] == LaneBranch && !Parent.Contains(Recipe))
			{
				Roots.Add(Recipe);
			}
		}
		Roots.Sort(ByDepthThenName);
		NextRow = 0;
		for (UIoARecipeData* Root : Roots)
		{
			Assign(Root);
		}
		LaneRows.Add(LaneBranch, NextRow);
	}

	// Columns: one step right of the furthest prerequisite in the era (plus the fan offset).
	TMap<UIoARecipeData*, int32> Column;
	TArray<UIoARecipeData*> ByDepth = Recipes;
	ByDepth.Sort([&](UIoARecipeData& A, UIoARecipeData& B) { return DepthOf(&A) < DepthOf(&B); });
	for (UIoARecipeData* Recipe : ByDepth)
	{
		int32 Value = 0;
		for (UIoARecipeData* Required : Recipe->Prerequisites)
		{
			if (const int32* RequiredColumn = Required ? Column.Find(Required) : nullptr)
			{
				Value = FMath::Max(Value, *RequiredColumn + 1);
			}
		}
		Column.Add(Recipe, Value + Shift.FindRef(Recipe));
	}

	// Lanes stacked top to bottom, each with its name and a faint rule.
	TMap<UIoARecipeData*, FVector2D> Pos;
	float Top = 10.f;
	int32 MaxColumn = 0;
	for (const TPair<UIoARecipeData*, int32>& Pair : Column)
	{
		MaxColumn = FMath::Max(MaxColumn, Pair.Value);
	}
	const float ContentWidth = TreeLeft * 2.f + MaxColumn * ColumnStep + UIoATechNode::Width;
	struct FLane { float Top; float Height; EIoATechBranch Branch; };
	TArray<FLane> Lanes;
	for (const EIoATechBranch LaneBranch : BranchOrder)
	{
		const int32 Rows = LaneRows[LaneBranch];
		if (Rows == 0)
		{
			continue;
		}
		for (UIoARecipeData* Recipe : Recipes)
		{
			if (Branch[Recipe] == LaneBranch && Row.Contains(Recipe))
			{
				Pos.Add(Recipe, FVector2D(TreeLeft + Column[Recipe] * ColumnStep, Top + LaneLabel + Row[Recipe] * RowStep));
			}
		}
		Lanes.Add({Top, LaneLabel + Rows * RowStep, LaneBranch});
		Top += LaneLabel + Rows * RowStep + LaneGap;
	}
	View->ContentSize = FVector2D(ContentWidth, Top);
	Links->SetVisibility(ESlateVisibility::HitTestInvisible);
	Place(World, Links, FVector2D::ZeroVector, View->ContentSize);
	for (int32 Index = 0; Index < Lanes.Num(); ++Index)
	{
		const FLane& Lane = Lanes[Index];
		if (Index > 0)
		{
			Place(World, Line(WidgetTree, IoAUI::GoldDim * FLinearColor(1.f, 1.f, 1.f, 0.3f)), FVector2D(16.f, Lane.Top - LaneGap / 2.f), FVector2D(ContentWidth - 32.f, 1.f));
		}
		Place(World, Line(WidgetTree, IoAUI::Gold), FVector2D(20.f, Lane.Top + 14.f), FVector2D(24.f, 2.f));
		UTextBlock* Label = IoAUI::MakeText(WidgetTree, FText::FromString(BranchName(Lane.Branch)).ToUpper(), 15, true, IoAUI::TextDim);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(World, Label, FVector2D(54.f, Lane.Top + 3.f), FVector2D(360.f, 26.f));
	}

	// Connections, routed through the gaps between columns and rows so they never cross a node or its name.
	const float BoxInset = (UIoATechNode::Width - UIoATechNode::Box) / 2.f;
	auto GapAfter = [](float NodeX) { return NodeX + UIoATechNode::Width + (ColumnStep - UIoATechNode::Width) / 2.f; };
	TSet<FIntPoint> Occupied;
	for (const TPair<UIoARecipeData*, FVector2D>& Pair : Pos)
	{
		Occupied.Add(FIntPoint(Column[Pair.Key], FMath::RoundToInt(Pair.Value.Y)));
	}
	for (UIoARecipeData* Recipe : Recipes)
	{
		for (UIoARecipeData* Required : Recipe->Prerequisites)
		{
			const FVector2D* From = Required ? Pos.Find(Required) : nullptr;
			const FVector2D* To = Pos.Find(Recipe);
			if (!From || !To)
			{
				continue;  // a prerequisite from an earlier era: listed in the card instead
			}
			const FVector2D Start(From->X + BoxInset + UIoATechNode::Box + 2.f, From->Y + UIoATechNode::Box / 2.f);
			const FVector2D End(To->X + BoxInset - 4.f, To->Y + UIoATechNode::Box / 2.f);
			const int32 FromColumn = Column[Required];
			const int32 ToColumn = Column[Recipe];
			TArray<FVector2D> Corners;
			bool bClear = FMath::IsNearlyEqual(From->Y, To->Y);
			for (int32 Between = FromColumn + 1; bClear && Between < ToColumn; ++Between)
			{
				bClear = !Occupied.Contains(FIntPoint(Between, FMath::RoundToInt(To->Y)));
			}
			if (bClear)
			{
				Corners = {Start, End};
			}
			else if (ToColumn == FromColumn + 1)
			{
				const float Mid = GapAfter(From->X);
				Corners = {Start, FVector2D(Mid, Start.Y), FVector2D(Mid, End.Y), End};
			}
			else
			{
				// Along the channel just above the target's row.
				const float Out = GapAfter(From->X);
				const float In = GapAfter(To->X - ColumnStep);
				const float Channel = To->Y - (RowStep - UIoATechNode::Height) / 2.f;
				Corners = {Start, FVector2D(Out, Start.Y), FVector2D(Out, Channel), FVector2D(In, Channel), FVector2D(In, End.Y), End};
			}
			FIoATechLink Link;
			Link.Points = Rounded(Corners);
			Link.Length = PathLength(Link.Points);
			Link.From = Required;
			Link.To = Recipe;
			Links->Links.Add(MoveTemp(Link));
		}
	}

	for (UIoARecipeData* Recipe : Recipes)
	{
		const FVector2D* At = Pos.Find(Recipe);
		if (!At)
		{
			continue;
		}
		UIoATechNode* Node = CreateWidget<UIoATechNode>(this, UIoATechNode::StaticClass());
		Node->Setup(Recipe);
		Node->OnHovered = [this](UIoATechNode* Hovered)
		{
			Hovered->TargetScale = 1.06f;
			if (!bPopupPinned)
			{
				ShowPopup(Hovered, false);
			}
		};
		Node->OnUnhovered = [this](UIoATechNode* Left)
		{
			Left->TargetScale = 1.f;
			if (!bPopupPinned && PopupNode == Left)
			{
				PopupHideAt = Clock + 0.3f;
			}
		};
		Node->OnClicked = [this](UIoATechNode* Clicked)
		{
			Select(Clicked->GetRecipe());
			ShowPopup(Clicked, true);
		};
		Place(World, Node, *At, FVector2D(UIoATechNode::Width, UIoATechNode::Height));
		Nodes.Add(Recipe, Node);
	}

	UpdateStates(false);
	if (const FEraView* Saved = EraViews.Find(Tier))
	{
		View->SetView(Saved->Offset, Saved->Zoom, true);
	}
	else
	{
		View->Fit(true, true);
	}
}

void UIoATechTreeWidget::UpdateStates(bool bAnimateUnlocks)
{
	const UIoAInventoryComponent* Inv = Inventory.Get();
	TSet<const UIoARecipeData*> Path;
	CollectPath(Selected.Get(), Path);
	TSet<const UIoARecipeData*> MatchSet;
	for (const TWeakObjectPtr<UIoARecipeData>& Match : Matches)
	{
		MatchSet.Add(Match.Get());
	}
	bool bNewUnlock = false;
	for (const TPair<TObjectPtr<UIoARecipeData>, TObjectPtr<UIoATechNode>>& Pair : Nodes)
	{
		UIoARecipeData* Recipe = Pair.Key;
		const EIoATechState State = StateOf(Recipe);
		const bool bIsSelected = Recipe == Selected.Get();
		Pair.Value->SetLook(State, bIsSelected, !bIsSelected && Path.Contains(Recipe), MatchSet.Contains(Recipe));
		const bool bKnown = KnownUnlocked.Contains(Recipe);
		if (State == EIoATechState::Unlocked && !bKnown)
		{
			KnownUnlocked.Add(Recipe);
			if (bAnimateUnlocks)
			{
				// Small pop of the node and its paths light up.
				Pair.Value->Scale = 1.3f;
				Pair.Value->TargetScale = 1.f;
				Pair.Value->SetRenderScale(FVector2D(1.3f));
				for (FIoATechLink& Link : Links->Links)
				{
					if (Link.From == Recipe)
					{
						Link.Reveal = 0.f;
					}
				}
				bNewUnlock = true;
			}
		}
	}
	for (FIoATechLink& Link : Links->Links)
	{
		Link.bOpen = Inv && Link.From.IsValid() && Inv->IsRecipeUnlocked(Link.From.Get());
		Link.bHighlighted = Selected.IsValid() && Path.Contains(Link.From.Get()) && Path.Contains(Link.To.Get());
	}
	if (bNewUnlock)
	{
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/IoA/Audio/S_Construir.S_Construir"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UGameplayStatics::PlaySound2D(this, Sound, 0.35f, 1.15f);
		}
	}
}

void UIoATechTreeWidget::Select(UIoARecipeData* Recipe)
{
	Selected = Recipe;
	UpdateStates(false);
}

void UIoATechTreeWidget::ShowPopup(UIoATechNode* Node, bool bPin)
{
	if (!Node)
	{
		return;
	}
	PopupHideAt = -1.f;
	bPopupPinned = bPin;
	PopupNode = Node;
	BuildPopup(Node->GetRecipe());
	Popup->SetVisibility(ESlateVisibility::Visible);
	PlacePopup();
}

void UIoATechTreeWidget::HidePopup()
{
	bPopupPinned = false;
	PopupHideAt = -1.f;
	PopupNode = nullptr;
	if (Popup)
	{
		Popup->SetVisibility(ESlateVisibility::Collapsed);
	}
	Actions.SetNum(TabActions);
}

void UIoATechTreeWidget::BuildPopup(UIoARecipeData* Recipe)
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	UVerticalBox* Body = Popup->GetBody();
	Body->ClearChildren();
	Actions.SetNum(TabActions);
	if (!Recipe || !Inv)
	{
		return;
	}
	UWidgetTree* Tree = Popup->WidgetTree;
	auto AddText = [&](const FText& Content, int32 Size, bool bBold, const FLinearColor& Colour, float Top = 0.f)
	{
		UTextBlock* Block = IoAUI::MakeText(Tree, Content, Size, bBold, Colour);
		Block->SetAutoWrapText(true);
		Body->AddChildToVerticalBox(Block)->SetPadding(FMargin(0.f, Top, 0.f, 0.f));
		return Block;
	};
	auto Heading = [&](const TCHAR* Label)
	{
		Body->AddChildToVerticalBox(IoAUI::MakeDivider(Tree, false, 0.4f))->SetPadding(FMargin(0.f, 10.f, 0.f, 6.f));
		AddText(FText::FromString(Label), 14, true, IoAUI::TextDim);
	};
	const UIoAItemData* Result = Recipe->Result;
	const TArray<FIoATechTier>& Tiers = Inv->TechTree->Tiers;
	auto EraNumeral = [&](int32 RecipeTier) { return Tiers.IsValidIndex(RecipeTier - 1) ? Tiers[RecipeTier - 1].Numeral.ToString() : FString::FromInt(RecipeTier); };

	AddText(RecipeName(Recipe), 24, true, IoAUI::GoldBright);
	AddText(FText::FromString(FString::Printf(TEXT("%s · Era %s"), BranchName(BranchOf(Recipe)), *EraNumeral(Recipe->Tier))), 15, false, IoAUI::TextDim, 2.f);
	if (Result && !Result->Description.IsEmpty())
	{
		AddText(Result->Description, 16, false, IoAUI::Text, 8.f);
	}

	// What it is good for: its numbers, and what it opens.
	TArray<FString> Uses;
	if (Result)
	{
		if (Result->AttackDamage > 0.f)
		{
			Uses.Add(FString::Printf(TEXT("Dano: %d"), FMath::RoundToInt(Result->AttackDamage)));
		}
		if (Result->AmmoItem)
		{
			Uses.Add(FString::Printf(TEXT("Dano à distância: %d"), FMath::RoundToInt(Result->RangedDamage)));
		}
		if (Result->BlowProtection > 0.f)
		{
			Uses.Add(FString::Printf(TEXT("Proteção contra golpes: %d%%"), FMath::RoundToInt(Result->BlowProtection * 100.f)));
		}
		if (Result->ColdProtection > 0.f)
		{
			Uses.Add(FString::Printf(TEXT("Proteção contra frio: %d%%"), FMath::RoundToInt(Result->ColdProtection * 100.f)));
		}
		if (Result->HungerRestore > 0.f)
		{
			Uses.Add(FString::Printf(TEXT("Fome: +%d"), FMath::RoundToInt(Result->HungerRestore)));
		}
		if (Result->ThirstRestore > 0.f)
		{
			Uses.Add(FString::Printf(TEXT("Sede: +%d"), FMath::RoundToInt(Result->ThirstRestore)));
		}
	}
	if (Recipe->ResultCount > 1)
	{
		Uses.Add(FString::Printf(TEXT("Rende %d por receita"), Recipe->ResultCount));
	}
	TArray<FString> Opens;
	for (const UIoARecipeData* Other : Inv->TechTree->Recipes)
	{
		if (Other && Other->Prerequisites.Contains(Recipe))
		{
			Opens.Add(RecipeName(Other).ToString());
		}
	}
	if (!Opens.IsEmpty())
	{
		const int32 Shown = FMath::Min(Opens.Num(), 5);
		FString List = FString::Join(TArrayView<const FString>(Opens.GetData(), Shown), TEXT(", "));
		if (Opens.Num() > Shown)
		{
			List += FString::Printf(TEXT(" e mais %d"), Opens.Num() - Shown);
		}
		Uses.Add(TEXT("Abre caminho para: ") + List);
	}
	if (!Uses.IsEmpty())
	{
		Heading(TEXT("UTILIDADE"));
		for (const FString& Use : Uses)
		{
			AddText(FText::FromString(Use), 15, false, IoAUI::Text, 2.f);
		}
	}

	Heading(TEXT("PRÉ-REQUISITOS"));
	if (Recipe->Prerequisites.IsEmpty())
	{
		AddText(FText::FromString(TEXT("Nenhum")), 15, false, IoAUI::TextDim, 2.f);
	}
	for (const UIoARecipeData* Required : Recipe->Prerequisites)
	{
		if (!Required)
		{
			continue;
		}
		const bool bHave = Inv->IsRecipeUnlocked(Required);
		const FLinearColor Colour = bHave ? CheckGreen : IoAUI::Warning;
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>();
		Row->AddChildToHorizontalBox(IoAUI::MakeImage(Tree, IoAUI::Glyph(bHave ? TEXT("Check") : TEXT("Cadeado")), 18.f, Colour))->SetVerticalAlignment(VAlign_Center);
		FString Label = RecipeName(Required).ToString();
		if (Required->Tier != Recipe->Tier)
		{
			Label += FString::Printf(TEXT("  (Era %s)"), *EraNumeral(Required->Tier));
		}
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(IoAUI::MakeText(Tree, FText::FromString(Label), 16, false, Colour));
		LabelSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		Body->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
	}

	Heading(TEXT("FABRICAÇÃO"));
	FText Where;
	if (!Recipe->RequiredStation.IsNone())
	{
		Where = FText::Format(FText::FromString(TEXT("Estação: {0}")), AIoACraftingStation::NameOf(this, Recipe->RequiredStation));
	}
	else
	{
		Where = FText::FromString(Recipe->Placeable ? TEXT("Construída com o martelo") : TEXT("À mão (B)"));
	}
	AddText(Where, 16, false, IoAUI::Text, 2.f);

	const bool bUnlocked = Inv->IsRecipeUnlocked(Recipe);
	UHorizontalBox* CostRow = Tree->ConstructWidget<UHorizontalBox>();
	const bool bAfford = Inv->GetKnowledgePoints() >= Recipe->KnowledgeCost;
	CostRow->AddChildToHorizontalBox(IoAUI::MakeImage(Tree, IoAUI::Glyph(TEXT("Estrela")), 20.f, IoAUI::GoldBright))->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* CostSlot = CostRow->AddChildToHorizontalBox(IoAUI::MakeText(Tree,
		FText::FromString(FString::Printf(TEXT("%d %s"), Recipe->KnowledgeCost, Recipe->KnowledgeCost == 1 ? TEXT("ponto") : TEXT("pontos"))), 18, true,
		bUnlocked || bAfford ? IoAUI::Gold : IoAUI::Warning));
	CostSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	CostSlot->SetVerticalAlignment(VAlign_Center);
	Body->AddChildToVerticalBox(CostRow)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));

	if (bUnlocked)
	{
		UHorizontalBox* Done = Tree->ConstructWidget<UHorizontalBox>();
		Done->AddChildToHorizontalBox(IoAUI::MakeImage(Tree, IoAUI::Glyph(TEXT("Check")), 20.f, CheckGreen))->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* DoneSlot = Done->AddChildToHorizontalBox(IoAUI::MakeText(Tree, FText::FromString(TEXT("Desbloqueada")), 19, true, CheckGreen));
		DoneSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		Body->AddChildToVerticalBox(Done)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	}
	else
	{
		FText WhyNot;
		const bool bCan = Inv->CanUnlock(Recipe, &WhyNot);
		UButton* Unlock = IoAUI::MakeGoldButton(Tree);
		Unlock->SetIsEnabled(bCan);
		Unlock->SetContent(IoAUI::MakeText(Tree, FText::FromString(TEXT("Desbloquear")), 21, true, bCan ? IoAUI::TextOnGold : IoAUI::TextDim));
		TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
		TWeakObjectPtr<UIoARecipeData> WeakRecipe = Recipe;
		OnClick(Unlock, [WeakInv, WeakRecipe] { if (WeakInv.IsValid()) WeakInv->RequestUnlock(WeakRecipe.Get()); });
		Body->AddChildToVerticalBox(Unlock)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
		if (!bCan && !WhyNot.IsEmpty())
		{
			UTextBlock* Reason = AddText(WhyNot, 15, false, IoAUI::Warning, 6.f);
			Reason->SetFont(FCoreStyle::GetDefaultFontStyle("Italic", 15));
		}
	}
	if (!bPopupPinned)
	{
		AddText(FText::FromString(TEXT("Clique para fixar")), 14, false, IoAUI::TextDim, 10.f);
	}
}

void UIoATechTreeWidget::PlacePopup()
{
	UIoATechNode* Node = PopupNode.Get();
	if (!Node || !Popup || Popup->GetVisibility() == ESlateVisibility::Collapsed)
	{
		return;
	}
	const FGeometry& Layer = View->GetOverlayLayer()->GetCachedGeometry();
	const FGeometry& NodeGeometry = Node->GetCachedGeometry();
	const FVector2D LayerSize = Layer.GetLocalSize();
	if (LayerSize.X < 10.f)
	{
		return;
	}
	// The node's square, in the layer's space.
	const float BoxInset = (UIoATechNode::Width - UIoATechNode::Box) / 2.f;
	const FVector2D TopLeft = Layer.AbsoluteToLocal(NodeGeometry.LocalToAbsolute(FVector2D(BoxInset, 0.f)));
	const FVector2D BottomRight = Layer.AbsoluteToLocal(NodeGeometry.LocalToAbsolute(FVector2D(BoxInset + UIoATechNode::Box, UIoATechNode::Box)));
	Popup->ForceLayoutPrepass();
	const FVector2D Size = Popup->GetDesiredSize();
	FVector2D At(BottomRight.X + 16.f, (TopLeft.Y + BottomRight.Y) / 2.f - Size.Y / 2.f);
	if (At.X + Size.X > LayerSize.X - 10.f)
	{
		At.X = TopLeft.X - 16.f - Size.X;  // flips to the left near the right edge
	}
	At.X = FMath::Clamp(At.X, 10.f, FMath::Max(10.f, LayerSize.X - Size.X - 10.f));
	At.Y = FMath::Clamp(At.Y, 10.f, FMath::Max(10.f, LayerSize.Y - Size.Y - 10.f));
	if (UCanvasPanelSlot* PopupSlot = Cast<UCanvasPanelSlot>(Popup->Slot))
	{
		PopupSlot->SetPosition(At);
	}
}

void UIoATechTreeWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Clock += InDeltaTime;
	if (!bOpen || !Popup || Popup->GetVisibility() == ESlateVisibility::Collapsed)
	{
		return;
	}
	// The card stays while the mouse travels from the node to it.
	if (PopupHideAt > 0.f && Clock >= PopupHideAt && !bPopupPinned && !Popup->IsHovered() && !(PopupNode.IsValid() && PopupNode->IsHovered()))
	{
		HidePopup();
		return;
	}
	PlacePopup();
}

void UIoATechTreeWidget::UpdateZoomText()
{
	if (ZoomText && View)
	{
		ZoomText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(View->GetZoom() * 100.f))));
	}
}

void UIoATechTreeWidget::HandleSearchChanged(const FText& NewText)
{
	Matches.Reset();
	MatchIndex = INDEX_NONE;
	const FString Query = Folded(NewText.ToString().TrimStartAndEnd());
	const UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Query.IsEmpty() && Inv && Inv->TechTree)
	{
		for (UIoARecipeData* Recipe : Inv->TechTree->Recipes)
		{
			if (Recipe && Recipe->Result && Folded(RecipeName(Recipe).ToString()).Contains(Query))
			{
				Matches.Add(Recipe);
			}
		}
	}
	SearchCount->SetText(Query.IsEmpty() ? FText::GetEmpty()
		: Matches.IsEmpty() ? FText::FromString(TEXT("nada"))
		: FText::FromString(FString::Printf(TEXT("%d"), Matches.Num())));
	UpdateStates(false);
	// Goes to the first match at once when it is in this era; Enter walks through all of them.
	if (!Matches.IsEmpty() && Matches[0].IsValid() && Matches[0]->Tier == Tier)
	{
		RunSearch(true);
	}
}

void UIoATechTreeWidget::HandleSearchCommitted(const FText& NewText, ETextCommit::Type Method)
{
	if (Method == ETextCommit::OnEnter)
	{
		RunSearch(true);
	}
}

void UIoATechTreeWidget::RunSearch(bool bNext)
{
	if (Matches.IsEmpty())
	{
		return;
	}
	MatchIndex = (MatchIndex + (bNext ? 1 : 0)) % Matches.Num();
	UIoARecipeData* Recipe = Matches[MatchIndex].Get();
	if (!Recipe)
	{
		return;
	}
	if (Recipe->Tier != Tier)
	{
		SwitchEra(Recipe->Tier);
	}
	Select(Recipe);
	if (const TObjectPtr<UIoATechNode>* Node = Nodes.Find(Recipe))
	{
		const UCanvasPanelSlot* NodeSlot = Cast<UCanvasPanelSlot>((*Node)->Slot);
		if (NodeSlot)
		{
			View->CenterOn(NodeSlot->GetPosition() + FVector2D(UIoATechNode::Width / 2.f, UIoATechNode::Box / 2.f), false);
		}
	}
}

void UIoATechTreeWidget::SearchTechnology(const FString& Query)
{
	if (Search)
	{
		Search->SetText(FText::FromString(Query));
		HandleSearchChanged(FText::FromString(Query));
		if (!Matches.IsEmpty() && MatchIndex == INDEX_NONE)
		{
			RunSearch(true);
		}
	}
}

void UIoATechTreeWidget::OpenTechnologyCard(UIoARecipeData* Recipe)
{
	if (!Recipe)
	{
		return;
	}
	if (Recipe->Tier != Tier)
	{
		SwitchEra(Recipe->Tier);
	}
	Select(Recipe);
	if (const TObjectPtr<UIoATechNode>* Node = Nodes.Find(Recipe))
	{
		ShowPopup(*Node, true);
	}
}

void UIoATechTreeWidget::ZoomView(float Factor)
{
	if (View)
	{
		View->ZoomBy(Factor);
	}
}

float UIoATechTreeWidget::GetViewZoom() const
{
	return View ? View->GetZoom() : 1.f;
}

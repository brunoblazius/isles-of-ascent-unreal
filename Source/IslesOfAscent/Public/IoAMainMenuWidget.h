#pragma once

#include "CoreMinimal.h"
#include "IoAScreenWidget.h"
#include "IoAMainMenuWidget.generated.h"

class UCanvasPanel;
class UEditableTextBox;
class UIoABodyData;

/**
 * The game's start screen, drawn over the island seen from the menu camera: continue, new world, settings, quit,
 * then the character list (with the chosen one standing in 3D beside it) and the new-character and new-world forms.
 */
UCLASS()
class ISLESOFASCENT_API UIoAMainMenuWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

public:
	/** In game (ESC): continue, settings, leave to the main menu. */
	void SetPauseMode() { bPauseMode = true; Page = EPage::Pause; }

protected:
	virtual void BuildTree() override;
	virtual void Refresh() override;

private:
	enum class EPage : uint8
	{
		Main,
		Characters,
		NewCharacter,
		NewWorld,
		Settings,
		Pause
	};

	void BuildMain();
	void BuildCharacters();
	void BuildNewCharacter();
	void BuildNewWorld();
	void BuildSettings();
	void BuildPause();
	void Go(EPage Next);
	void UpdatePreview();

	EPage Page = EPage::Main;

	bool bPauseMode = false;

	/** The character list is choosing who joins a friend's game (address field) instead of who plays a world. */
	bool bJoinMode = false;

	FText TypedAddress;

	/** Shown once on the main page (lost connection, host not found). */
	FString Error;

	/** World the character list will play in. */
	FString World;

	FString SelectedCharacter;

	TWeakObjectPtr<UIoABodyData> NewBody;
	FText TypedName;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Content;

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> NameBox;

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> AddressBox;
};

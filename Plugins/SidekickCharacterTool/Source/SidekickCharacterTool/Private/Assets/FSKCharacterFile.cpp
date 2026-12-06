// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#include "Assets/FSKCharacterFile.h"
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

/**
 * Reads the Sidekick Character file
 * 
 * @param FilePath path to the .sk file
 * @return the read data from the file in a more accesible format.
 */
SKFileData FSKCharacterFile::ReadSKFile(const FString FilePath)
{
	SKFileData FileData;	
	TArray<FString> Lines;
	
	if (FFileHelper::LoadFileToStringArray(Lines, *FilePath))
	{
		bool bReadParts = false;
		bool bReadColorSet = false;
		bool bReadColorProperty = false;
		bool bReadMT = false;
		
		for (int i = 0; i < Lines.Num(); ++i)
		{
			FString Line = Lines[i];
		
			if (Line.StartsWith(TEXT("Species")))
			{
				bReadParts = false;
				bReadColorSet = false;
				bReadColorProperty = false;
				bReadMT = false;
			} 
			else if (Line.StartsWith(TEXT("Parts")))
			{
				bReadParts = true;              
				bReadColorSet = false;           
				bReadColorProperty = false;      
				bReadMT = false;
				continue; // as the line contains no other important information
			}
			else if (Line.StartsWith(TEXT("ColorSet")))
			{
				bReadParts = false;              
				bReadColorSet = true;           
				bReadColorProperty = false;      
				bReadMT = false;
				continue; // as the line contains no other important information
			}
			else if (Line.StartsWith(TEXT("ColorRows")))
			{
				bReadParts = false;
				bReadColorSet = false;
				bReadColorProperty = true;
				bReadMT = false;
				continue; // as the line contains no other important information
			}
			else if (Line.StartsWith(TEXT("BlendShapes")))
			{
				bReadParts = false;
				bReadColorSet = false;
				bReadColorProperty = false;
				bReadMT = true;
				continue; // as the line contains no other important information
			}
			
			if (Line.StartsWith(TEXT("Species")))
			{
				// Conforms the Specie data
				
				TArray<FString> SpecieTokens;
				Line.ParseIntoArray(SpecieTokens, TEXT(":"), true);
				FString SpecieName = SpecieTokens[1];
				FileData.SpecieID = FCString::Atoi(*SpecieName);
			}
			else if (bReadParts)
			{
				// Conforms the Part data
				FString PartTypeLine = Lines[i+1];
				
				TArray<FString> NameTokens;
				TArray<FString> TypeTokens;
				Line.ParseIntoArray(NameTokens, TEXT(":"), true);
				PartTypeLine.ParseIntoArray(TypeTokens, TEXT(":"), true);

				FString PartName = NameTokens[1].TrimStartAndEnd();
				FString PartTypeName = TypeTokens[1].TrimStartAndEnd();

				FileData.Parts.Add(PartTypeName, PartName);
				
				// skip the next two lines as those were read above.
				i+=2;
			}
			else if (bReadMT)
			{
				// Assume that the 3 lines after blendshape are the shape attributes
				for (int x = 0; x < 3; ++x)
				{
					// Check if line exists, as blendshapes appear at the end of the file, and dont
					// have to be included.
					if (i+x >= Lines.Num())
					{
						break;
					}
					
					FString MorphTargetLine = Lines[i+x];
					
					if (!MorphTargetLine.StartsWith(TEXT("  ")))
					{
						continue;
					}
					
					TArray<FString> NameTokens;
					MorphTargetLine.ParseIntoArray(NameTokens, TEXT(":"), true);

					FString MTAttribute = NameTokens[0].TrimStartAndEnd();
					FString MTValueString = NameTokens[1].TrimStartAndEnd();
					
					float MTValue = FCString::Atof(*MTValueString);
					
					if (MTAttribute == "MuscleValue")
					{
						// Muscles value in unity is stored -100 to 100
						MTValue = ( MTValue + 100.0f ) / 200.0f;
						MTAttribute = "MTBodyMusculature";
					}
					else if (MTAttribute == "BodyTypeValue")
					{
						MTValue = MTValue / 100.0f;
						MTAttribute = "MTBodyType";
					}
					else if (MTAttribute == "BodySizeValue")
					{
						MTValue = MTValue / 100.0f;
						MTAttribute = "MTBodySize";
					}
					
					FileData.MorphTargets.Add(MTAttribute, MTValue);
				}
			}
			else if (bReadColorProperty)
			{
				int32 ColorID = -1;
				FString DataEntry = "";
				TArray<FString> ColorProperyTokens;
				
				if (Line.StartsWith(TEXT("- ColorProperty:")))
				{
					Line.ParseIntoArray(ColorProperyTokens, TEXT(":"), true);
					ColorID = FCString::Atoi(*ColorProperyTokens[1].TrimStartAndEnd());

					for (int PropertyLineIndex = 1; PropertyLineIndex <= 6; ++PropertyLineIndex)
					{
						Lines[i+PropertyLineIndex].ParseIntoArray(ColorProperyTokens, TEXT(":"), true);
						
						if (ColorProperyTokens.Num() < 2)
						{
							i += (PropertyLineIndex - 1);
							break;
						}
						
						FString AttributeKey = ColorProperyTokens[0].TrimStartAndEnd();
						FString AttributeValue = ColorProperyTokens[1].TrimStartAndEnd();
				
						if (AttributeKey == "MainColor"){ FileData.MainColor.Add(ColorID, AttributeValue); }
						else if (AttributeKey == "Metallic"){ FileData.Metallic.Add(ColorID, AttributeValue); }
						else if (AttributeKey == "Smoothness"){ FileData.Smoothness.Add(ColorID, AttributeValue); }
						else if (AttributeKey == "Reflection"){ FileData.Reflection.Add(ColorID, AttributeValue); }
						else if (AttributeKey == "Emission"){ FileData.Emission.Add(ColorID, AttributeValue); }
						else if (AttributeKey == "Opacity"){ FileData.Opacity.Add(ColorID, AttributeValue); }
						else
						{
							i += (PropertyLineIndex - 1);
							break;
						}
					}
				}
			}
		}
	}
	
	return FileData;
}

/**
 * Writes the Sidekick Character file
 * 
 * @param FilePath Path of the newly generated file
 * @param SKData The data that will be written into the file
 * @return true if the file was seriealised successfully.
 */
bool FSKCharacterFile::WriteSKFile(const SKFileData SKData, const FString FilePath)
{
	// todo: Get file name, and use as name
	
	TArray<FString> Lines;
	
	FString Name = "";
	Lines.Add("Name: " + Name);
	
	Lines.Add("Species: " + FString::FromInt(SKData.SpecieID));
	
	Lines.Add("Parts:");
	
	for (auto Part : SKData.Parts)
	{
		Lines.Add("- Name: " + Part.Value);
		Lines.Add("  PartType: " + Part.Key);
		Lines.Add("  PartVersion: 1");	// hardcoded as not used
	}
	
	Lines.Add("ColorRows:");
	for (auto ColorData : SKData.MainColor)
	{
		Lines.Add("- ColorProperty: " + FString::FromInt(ColorData.Key));
		Lines.Add("  MainColor: " + ColorData.Value);
	}
	
	Lines.Add("BlendShapes:");
	Lines.Add("  BodyTypeValue: " + FString::SanitizeFloat(SKData.MorphTargets["MTBodyType"] * 100.0f));
	Lines.Add("  BodySizeValue: " + FString::SanitizeFloat(SKData.MorphTargets["MTBodySize"] * 100.0f));
	Lines.Add("  MuscleValue: " + FString::SanitizeFloat((SKData.MorphTargets["MTBodyMusculature"] * 200.0f) - 100.0f));
	
	return FFileHelper::SaveStringArrayToFile(Lines, *FilePath);
}


/**
 * Creates a selection file dialog, to select a .sk file.
 * 
 * @param OutPath path to the .sk file
 * @return true if a file was selected, else false.
 */
bool FSKCharacterFile::OpenFileDialog(FString& OutPath)
{
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (!DesktopPlatform)
	{
		return false;
	}

	const void* ParentWindowHandle = nullptr;

	// Allow only .yaml files
	FString Filter = TEXT("Sidekick Character Files (*.sk)|*.sk");

	TArray<FString> OutFiles;
	bool bOpened = DesktopPlatform->OpenFileDialog(
		ParentWindowHandle,
		TEXT("Select a Sidekick File"),
		FPaths::ProjectDir(),
		TEXT(""),
		Filter,
		EFileDialogFlags::None,
		OutFiles
	);

	if (bOpened && OutFiles.Num() > 0)
	{
		OutPath = OutFiles[0];
		return true;
	}

	return false;
}


/**
 * Creates a save file dialog, for a .sk file.
 * 
 * @param OutPath path to the .sk file
 * @return true if a file was selected, else false.
 */
bool FSKCharacterFile::SaveFileDialog(FString& OutPath)
{
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (!DesktopPlatform)
	{
		return false;
	}

	const void* ParentWindowHandle = nullptr;

	// Allow only .yaml files
	FString Filter = TEXT("Sidekick Character Files (*.sk)|*.sk");

	TArray<FString> OutFiles;
	bool bOpened = DesktopPlatform->SaveFileDialog(
		ParentWindowHandle,
		TEXT("Select a Sidekick File"),
		FPaths::ProjectDir(),
		TEXT(""),
		Filter,
		EFileDialogFlags::None,
		OutFiles
	);

	if (bOpened && OutFiles.Num() > 0)
	{
		OutPath = OutFiles[0];
		return true;
	}

	return false;
}
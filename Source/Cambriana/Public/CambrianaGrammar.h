#pragma once

#include "CoreMinimal.h"
#include "CambrianaBuild.h"
#include "UObject/Object.h"

#include "CambrianaGrammar.generated.h"

class UAssetImportData;

/** How stiff Bake to Skeletal Mesh makes the physics asset. */
USTRUCT()
struct FCambrianaBakeSettings
{
	GENERATED_BODY()

	/**
	 * Scales the whole plant's stiffness: each physics body's drive back to its bind pose has this times radius^4 / length of the
	 * body's bones, in centimetres, as its stiffness.
	 */
	UPROPERTY(EditAnywhere, Category = "Bake", meta = (ClampMin = "0"))
	float PhysicsStiffness = 25000.0f;

	bool operator==(const FCambrianaBakeSettings&) const = default;
};

/** Interim grammar asset: grammar text (.lsys, or legacy .ls), a seed, parameter values, size, surfacer and bake settings and, when imported, its source file. */
UCLASS(BlueprintType)
class CAMBRIANA_API UCambrianaGrammar : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Grammar", meta = (MultiLine = "true"))
	FString GrammarText;

	UPROPERTY(EditAnywhere, Category = "Grammar")
	uint32 Seed = 0;

	/** Values set for the text's parameters; a parameter without one uses the text's value. Kept when the text stops declaring the name. */
	UPROPERTY()
	TArray<FCambrianaParameterValue> ParameterValues;

	/** Used by live actors without a size override; for .lsys text, only when the text states neither size nor step. */
	UPROPERTY(EditAnywhere, Category = "Size")
	ECambrianaSizeMode SizeMode = ECambrianaSizeMode::Fit;

	/** Target size in Fit mode, step length in Step mode. */
	UPROPERTY(EditAnywhere, Category = "Size", meta = (ClampMin = "0.01", Units = "Centimeters"))
	double SizeValue = 200.0;

	UPROPERTY(EditAnywhere, Category = "Surfacer")
	ECambrianaSurface Surface = ECambrianaSurface::Tubes;

	/** Closed form as assets saved before Surface hold it; PostLoad converts it to Surface. */
	UPROPERTY()
	bool bClosedForm_DEPRECATED = true;

	UPROPERTY(EditAnywhere, Category = "Surfacer", meta = (ClampMin = "3"))
	int32 Sides = 8;

	UPROPERTY(EditAnywhere, Category = "Surfacer", meta = (ClampMin = "0", Units = "Centimeters"))
	double MinThickness = 0.0;

	/** Blobs: the voxels across the largest dimension of the bones' reach. Used for .lsys text only when it states no blobresolution. */
	UPROPERTY(EditAnywhere, Category = "Surfacer", meta = (ClampMin = "8", ClampMax = "1024"))
	int32 BlobResolution = 96;

	/** Blobs: how far each bone's field reaches, as a multiple of its radius; larger values melt neighbouring bones together further. Used for .lsys text only when it states no blobblend. */
	UPROPERTY(EditAnywhere, Category = "Surfacer", meta = (ClampMin = "1.01", ClampMax = "16"))
	double BlobBlend = 2.0;

	/** Blobs: how the bones' field becomes triangles. Used by live actors without a polygoniser override. */
	UPROPERTY(EditAnywhere, Category = "Surfacer")
	ECambrianaPolygoniser Polygoniser = ECambrianaPolygoniser::SurfaceNets;

	UPROPERTY(EditAnywhere, Category = "Bake", meta = (ShowOnlyInnerProperties))
	FCambrianaBakeSettings Bake;

#if WITH_EDITORONLY_DATA
	UPROPERTY(EditAnywhere, Instanced, Category = "ImportSettings")
	TObjectPtr<UAssetImportData> AssetImportData;
#endif

	/** Sets each size and surfacer setting to the grammar text's, or the default where the text states none. */
	void StartSettingsFromGrammarText();

	/** The surface the asset's own build uses: the grammar text's when it states one, else the asset's. */
	ECambrianaSurface GetSurfaceUsed() const;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnGrammarChanged, const UCambrianaGrammar*);

	/** Broadcast after any grammar asset changes. */
	static FOnGrammarChanged& OnGrammarChanged();

	virtual void PostInitProperties() override;
	virtual void PostLoad() override;
#if WITH_EDITORONLY_DATA
	virtual void GetAssetRegistryTags(FAssetRegistryTagsContext Context) const override;
#endif

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditUndo() override;
#endif

private:
	// Details asks for the surface used every frame; reading it parses the text through the core.
	// Invariant: StatedSettings == Cambriana::ReadStatedSettings(StatedSettingsText), true initially for empty text.
	mutable FString StatedSettingsText;
	mutable FCambrianaStatedSettings StatedSettings;
};

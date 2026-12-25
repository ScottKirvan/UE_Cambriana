#pragma once

#include "CoreMinimal.h"
#include "CambrianaBuild.h"
#include "DynamicMeshActor.h"

#include "CambrianaLiveActor.generated.h"

class UCambrianaGrammar;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/** The live actor's settings that have an override toggle. */
struct FCambrianaOverridableSettings
{
	double Recursion = 0.0;
	double BasicAngle = 0.0;
	double Thickness = 0.0;
	ECambrianaSizeMode SizeMode = ECambrianaSizeMode::Fit;
	double SizeValue = 0.0;
	int32 Sides = 0;
	ECambrianaSurface Surface = ECambrianaSurface::Tubes;
	double MinThickness = 0.0;
	int32 BlobResolution = 0;
	double BlobBlend = 0.0;
	ECambrianaPolygoniser Polygoniser = ECambrianaPolygoniser::SurfaceNets;
};

/** Dynamic-mesh actor that rebuilds its mesh from a grammar whenever its inputs change. */
UCLASS()
class CAMBRIANA_API ACambrianaLiveActor : public ADynamicMeshActor
{
	GENERATED_BODY()

public:
	ACambrianaLiveActor();

	UPROPERTY(EditAnywhere, Category = "Cambriana")
	TObjectPtr<UCambrianaGrammar> Grammar;

	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (MultiLine = "true", EditCondition = "Grammar == nullptr"))
	FString InlineGrammar;

	UPROPERTY(EditAnywhere, Category = "Cambriana")
	uint32 Seed = 0;

	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (InlineEditConditionToggle))
	bool bOverrideRecursion = false;

	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (EditCondition = "bOverrideRecursion", ClampMin = "0"))
	double Recursion = 4.0;

	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (InlineEditConditionToggle))
	bool bOverrideBasicAngle = false;

	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (EditCondition = "bOverrideBasicAngle", Units = "Degrees"))
	double BasicAngle = 25.0;

	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (InlineEditConditionToggle))
	bool bOverrideThickness = false;

	/** Percent of segment length. */
	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (EditCondition = "bOverrideThickness", ClampMin = "0"))
	double Thickness = 50.0;

	// No EditCondition from here on: these values can apply with their override off, so the Details customization shows each
	// override inline and greys a value only while the build does not use it (UsesOwnValue).
	UPROPERTY(EditAnywhere, Category = "Cambriana")
	bool bOverrideMinThickness = false;

	/** The min thickness applies over .lsys text's minthickness and a grammar asset's min thickness. Without either it always applies. */
	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (ClampMin = "0", Units = "Centimeters"))
	double MinThickness = 0.0;

	UPROPERTY(EditAnywhere, Category = "Cambriana")
	bool bOverrideSurface = false;

	/** The surface applies over .lsys text's surface and a grammar asset's surface. Without either it always applies. */
	UPROPERTY(EditAnywhere, Category = "Cambriana")
	ECambrianaSurface Surface = ECambrianaSurface::Tubes;

	/** Closed form and its override as actors saved before Surface hold them; PostLoad converts them to Surface and its override. */
	UPROPERTY()
	bool bOverrideClosedForm_DEPRECATED = false;

	UPROPERTY()
	bool bClosedForm_DEPRECATED = true;

	UPROPERTY(EditAnywhere, Category = "Cambriana")
	bool bOverrideSides = false;

	/** The sides apply over .lsys text's sides and a grammar asset's sides. Without either they always apply. */
	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (ClampMin = "3"))
	int32 Sides = 8;

	UPROPERTY(EditAnywhere, Category = "Cambriana")
	bool bOverrideBlobResolution = false;

	/** Blobs: the voxels across the largest dimension of the bones' reach. Applies over .lsys text's blobresolution and a grammar asset's blob resolution. Without either it always applies. */
	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (ClampMin = "8", ClampMax = "1024"))
	int32 BlobResolution = 96;

	UPROPERTY(EditAnywhere, Category = "Cambriana")
	bool bOverrideBlobBlend = false;

	/** Blobs: how far each bone's field reaches, as a multiple of its radius. Applies over .lsys text's blobblend and a grammar asset's blob blend. Without either it always applies. */
	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (ClampMin = "1.01", ClampMax = "16"))
	double BlobBlend = 2.0;

	UPROPERTY(EditAnywhere, Category = "Cambriana")
	bool bOverridePolygoniser = false;

	/** Blobs: how the bones' field becomes triangles. Applies over a grammar asset's polygoniser; without one it always applies. */
	UPROPERTY(EditAnywhere, Category = "Cambriana")
	ECambrianaPolygoniser Polygoniser = ECambrianaPolygoniser::SurfaceNets;

	UPROPERTY(EditAnywhere, Category = "Cambriana")
	bool bOverrideSize = false;

	/** The size mode and value apply over a grammar asset's size and over .lsys text's size or step. Without an asset, .ls text always uses them. */
	UPROPERTY(EditAnywhere, Category = "Cambriana")
	ECambrianaSizeMode SizeMode = ECambrianaSizeMode::Fit;

	/** Target size in Fit mode, step length in Step mode. */
	UPROPERTY(EditAnywhere, Category = "Cambriana", meta = (ClampMin = "0.01", Units = "Centimeters"))
	double SizeValue = 200.0;

	void SetGrammar(UCambrianaGrammar* NewGrammar);

	/** Placement from a grammar asset: references it, copies its seed, and starts each overridable setting from the text, else the asset, else the default. */
	void PlaceFromGrammar(UCambrianaGrammar* Source);

	/** The value each overridable setting starts from: the grammar text's when it states the setting, else the grammar asset's, else the default. */
	FCambrianaOverridableSettings GetStartingSettings() const;

	/** The properties of the overridable settings, each reset on its own to its starting value. */
	static TConstArrayView<FName> GetStartingValueProperties();

	bool IsAtStartingValue(FName PropertyName) const;
	void ResetToStartingValue(FName PropertyName);

	/** Whether the build uses the actor's own value of an overridable setting: its override is on, or neither the grammar text nor a grammar asset gives the setting; blob settings only while the build's surface is Blobs. */
	bool UsesOwnValue(FName PropertyName) const;

	/** The surface the build uses: the actor's when its override is on, else the grammar text's when it states one, else the grammar asset's, else the actor's. */
	ECambrianaSurface GetSurfaceUsed() const;

	FCambrianaBuildInput MakeBuildInput() const;

	/** The build input of a live actor referencing Grammar with every override off and Grammar's seed. */
	static FCambrianaBuildInput MakeBuildInputFor(const UCambrianaGrammar& Grammar);

	void Rebuild();

	int32 GetBuildCount() const { return BuildCount; }
	const FCambrianaBuildInput& GetLastBuildInput() const { return LastBuildInput; }
	const FCambrianaBuildReport& GetLastBuildReport() const { return LastBuildReport; }

	static void RebuildActorsUsing(const UCambrianaGrammar* ChangedGrammar);

	virtual void PostActorCreated() override;
	virtual void PostLoad() override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void RebuildIfInputChanged();
	const FCambrianaStatedSettings& GetStatedSettings() const;
	FCambrianaBuildInput MakeBuildInputWith(const UCambrianaGrammar* InGrammar, uint32 InSeed) const;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> PreviewBaseMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMaterials;

	int32 BuildCount = 0;
	FCambrianaBuildInput LastBuildInput;
	FCambrianaBuildReport LastBuildReport;

	// The Details reset arrows query the starting settings every frame; reading them parses the text through the core.
	// Invariant: StatedSettings == Cambriana::ReadStatedSettings(StatedSettingsText), true initially for empty text.
	mutable FString StatedSettingsText;
	mutable FCambrianaStatedSettings StatedSettings;
};

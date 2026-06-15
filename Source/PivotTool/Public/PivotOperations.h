// PivotOperations.h
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

// 27 пресетів: 3 позиції по кожній осі (min/center/max) → 3³ = 27
enum class EPivotPreset : uint8
{
	BoundMin = 0,     // (-X, -Y, -Z)
	BoundCenter,      // (0,  0,  0)  - reset
	BoundMax,         // (+X, +Y, +Z)
	// ... всі 27 комбінацій
};

struct FPivotOperations
{
	// ── Preset ──────────────────────────────────────────
	// XNorm/YNorm/ZNorm: 0.0=min, 0.5=center, 1.0=max
	static void ApplyPreset(AActor* Actor, float XNorm, float YNorm, float ZNorm);

	// ── Offset ──────────────────────────────────────────
	static void ApplyOffset(AActor* Actor, FVector Offset, bool bWorldSpace);

	// ── Gizmo → Pivot ───────────────────────────────────
	static void SetFromGizmo(AActor* Actor);
	
	static FBox GetLocalBounds(AActor* Actor);
	
	static FBox GetWorldBounds(AActor* Actor);

	// ── Reset ───────────────────────────────────────────
	static void ResetPivot(AActor* Actor);

	// ── Copy / Paste ────────────────────────────────────
	static FVector CopyPivot(AActor* Actor, bool bWorldSpace);
	static void    PastePivot(AActor* Actor, FVector CopiedPivot, bool bWorldSpace);

	// ── Bake into StaticMesh ────────────────────────────
	// Переміщує всі вершини меша так щоб origin == поточний PivotOffset
	static void BakePivot(AActor* Actor, bool bKeepActorsInPlace,
						  bool bFreezeRotation, bool bFreezeScale);

	// ── Align multiple actors ───────────────────────────
	// Axis: 0=X, 1=Y, 2=Z;  bMin: вирівнювання по мінімуму чи максимуму
	static void AlignActors(TArray<AActor*> Actors, int32 Axis, bool bMin);

private:
	static FBox GetActorBounds(AActor* Actor);
};
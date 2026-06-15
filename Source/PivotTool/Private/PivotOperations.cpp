// PivotOperations.cpp
#include "PivotOperations.h"
#include "Editor.h"                       // GEditor
#include "ScopedTransaction.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "Misc/ScopedSlowTask.h"
#include "EditorModeManager.h"
#include "Components/ShapeComponent.h"
#include "Components/BrushComponent.h"
#include "Components/SkeletalMeshComponent.h"

// ── Helpers ──────────────────────────────────────────────────────────────────

FBox FPivotOperations::GetActorBounds(AActor* Actor)
{
    FVector Origin, BoxExtent;
    Actor->GetActorBounds(false, Origin, BoxExtent);
    return FBox(Origin - BoxExtent, Origin + BoxExtent);
}

// ── Preset ───────────────────────────────────────────────────────────────────

// PivotOperations.cpp

void FPivotOperations::ApplyPreset(AActor* Actor, float XNorm, float YNorm, float ZNorm)
{
    if (!Actor) return;

    const FScopedTransaction Transaction(NSLOCTEXT("PivotTool","ApplyPreset","Apply Pivot Preset"));
    Actor->Modify();

    // ── Рахуємо bounds у LOCAL space меша ──────────────────────────────────
    FBox LocalBounds(EForceInit::ForceInit);

    UStaticMeshComponent* SMComp = Actor->FindComponentByClass<UStaticMeshComponent>();
    if (SMComp && SMComp->GetStaticMesh())
    {
        // GetStaticMesh()->GetBoundingBox() — bounds у local space меша
        LocalBounds = SMComp->GetStaticMesh()->GetBoundingBox();
    }
    else
    {
        // Fallback: беремо local-space bounds через компоненти
        for (UActorComponent* Comp : Actor->GetComponents())
        {
            UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Comp);
            if (PrimComp)
            {
                FBoxSphereBounds CompBounds = PrimComp->CalcLocalBounds();
                LocalBounds += CompBounds.GetBox();
            }
        }
    }

    if (!LocalBounds.IsValid) return;

    // ── Інтерполюємо точку у local space ───────────────────────────────────
    FVector LocalPoint;
    LocalPoint.X = FMath::Lerp(LocalBounds.Min.X, LocalBounds.Max.X, XNorm);
    LocalPoint.Y = FMath::Lerp(LocalBounds.Min.Y, LocalBounds.Max.Y, YNorm);
    LocalPoint.Z = FMath::Lerp(LocalBounds.Min.Z, LocalBounds.Max.Z, ZNorm);

    // SetPivotOffset очікує offset у local space актора
    // LocalPoint вже є у local space — але треба врахувати RelativeTransform компонента
    FTransform CompRelative = SMComp ? SMComp->GetRelativeTransform() : FTransform::Identity;
    FVector ActorLocalOffset = CompRelative.TransformPosition(LocalPoint);

    Actor->SetPivotOffset(ActorLocalOffset);

    GEditor->RedrawAllViewports();
}

/*void FPivotOperations::ApplyPreset(AActor* Actor, float XNorm, float YNorm, float ZNorm)
{
    if (!Actor) return;

    const FScopedTransaction Transaction(NSLOCTEXT("PivotTool","ApplyPreset","Apply Pivot Preset"));
    Actor->Modify();

    FBox Bounds = GetActorBounds(Actor);
    FVector NewPivotWorld;
    NewPivotWorld.X = FMath::Lerp(Bounds.Min.X, Bounds.Max.X, XNorm);
    NewPivotWorld.Y = FMath::Lerp(Bounds.Min.Y, Bounds.Max.Y, YNorm);
    NewPivotWorld.Z = FMath::Lerp(Bounds.Min.Z, Bounds.Max.Z, ZNorm);

    // PivotOffset зберігається у локальному просторі відносно origin актора
    FTransform ActorTransform = Actor->GetActorTransform();
    FVector LocalOffset = ActorTransform.InverseTransformPosition(NewPivotWorld);
    Actor->SetPivotOffset(LocalOffset);

    GEditor->RedrawAllViewports();
}*/

// ── Offset ───────────────────────────────────────────────────────────────────

void FPivotOperations::ApplyOffset(AActor* Actor, FVector Offset, bool bWorldSpace)
{
    if (!Actor) return;

    const FScopedTransaction Transaction(NSLOCTEXT("PivotTool","ApplyOffset","Apply Pivot Offset"));
    Actor->Modify();

    if (bWorldSpace)
    {
        // Конвертуємо world-space offset → local
        FTransform ActorTransform = Actor->GetActorTransform();
        Offset = ActorTransform.InverseTransformVector(Offset);
    }

    FVector CurrentOffset = Actor->GetPivotOffset();
    Actor->SetPivotOffset(CurrentOffset + Offset);

    GEditor->RedrawAllViewports();
}

// ── Set from Gizmo ───────────────────────────────────────────────────────────

void FPivotOperations::SetFromGizmo(AActor* Actor)
{
    if (!Actor) return;

    const FScopedTransaction Transaction(NSLOCTEXT("PivotTool","SetGizmo","Set Pivot from Gizmo"));
    Actor->Modify();

    // GEditor зберігає позицію gizmo тут:
    FVector GizmoWorld = GLevelEditorModeTools().GetWidgetLocation();
    FTransform ActorTransform = Actor->GetActorTransform();
    FVector LocalOffset = ActorTransform.InverseTransformPosition(GizmoWorld);
    Actor->SetPivotOffset(LocalOffset);

    GEditor->RedrawAllViewports();
}

FBox FPivotOperations::GetLocalBounds(AActor* Actor)
{
    if (!Actor) return FBox(EForceInit::ForceInit);

    FBox LocalBox(EForceInit::ForceInit);

    for (UActorComponent* Comp : Actor->GetComponents())
    {
        UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Comp);
        if (!Prim || !Prim->IsRegistered()) continue;

        bool bIsVisualComp = false;

        if (UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Prim))
        {
            // Покриває: UStaticMeshComponent, UInstancedStaticMeshComponent,
            // UHierarchicalInstancedStaticMeshComponent, USplineMeshComponent
            // — всі є дочірніми від UStaticMeshComponent
            bIsVisualComp = (SMC->GetStaticMesh() != nullptr);
        }
        else if (USkeletalMeshComponent* SKC = Cast<USkeletalMeshComponent>(Prim))
        {
            // Покриває: USkeletalMeshComponent, UPoseableMeshComponent
            bIsVisualComp = (SKC->GetSkeletalMeshAsset() != nullptr);
        }
        else if (Prim->IsA<UBrushComponent>())
        {
            // BSP Brush — але НЕ рахуємо через CalcLocalBounds
            // він буде оброблений окремо нижче через GetActorBounds
            bIsVisualComp = false;
        }
        else if (Prim->IsA<UShapeComponent>())
        {
            // UCapsuleComponent, UBoxComponent, USphereComponent — чисто collision
            bIsVisualComp = false;
        }
        else
        {
            // UProceduralMeshComponent, UGeometryCollectionComponent,
            // URuntimeMeshComponent, Paper2D UPaperSpriteComponent тощо
            // Перевіряємо видимість і що bounds не нульові
            FBoxSphereBounds TestBounds = Prim->CalcLocalBounds();
            bIsVisualComp = !Prim->bHiddenInGame
                && TestBounds.SphereRadius > KINDA_SMALL_NUMBER;
        }

        if (!bIsVisualComp) continue;

        FBoxSphereBounds CompLocalBounds = Prim->CalcLocalBounds();
        FBox CompBox = CompLocalBounds.GetBox();
        if (!CompBox.IsValid) continue;

        LocalBox += CompBox.TransformBy(Prim->GetRelativeTransform());
    }

    // ── Brush/BSP — окрема безпечна логіка без SetActorRotation ──────────────
    // Для Brush CalcLocalBounds ненадійний, але GetActorBounds працює коректно
    // якщо actor не повернутий. Для повернутого Brush — беремо world bounds
    // і трансформуємо в local space (точніше ніж скидати rotation)
    if (!LocalBox.IsValid && Actor->FindComponentByClass<UBrushComponent>())
    {
        FVector Origin, Extent;
        Actor->GetActorBounds(false, Origin, Extent);
        if (!Extent.IsNearlyZero())
        {
            FBox WorldBox(Origin - Extent, Origin + Extent);
            LocalBox = WorldBox.TransformBy(Actor->GetActorTransform().Inverse());
        }
    }

    // ── Universal fallback для будь-чого іншого ───────────────────────────────
    if (!LocalBox.IsValid)
    {
        FVector Origin, Extent;
        Actor->GetActorBounds(false, Origin, Extent);
        if (!Extent.IsNearlyZero())
        {
            FBox WorldBox(Origin - Extent, Origin + Extent);
            LocalBox = WorldBox.TransformBy(Actor->GetActorTransform().Inverse());
        }
    }

    return LocalBox;
}

FBox FPivotOperations::GetWorldBounds(AActor* Actor)
{
    if (!Actor) return FBox(EForceInit::ForceInit);

    // Беремо точний local box і трансформуємо в world space
    FBox LocalBox = GetLocalBounds(Actor);
    if (LocalBox.IsValid)
        return LocalBox.TransformBy(Actor->GetActorTransform());

    // Fallback
    FVector Origin, Extent;
    Actor->GetActorBounds(false, Origin, Extent);
    return FBox(Origin - Extent, Origin + Extent);
}

// ── Reset ─────────────────────────────────────────────────────────────────────

void FPivotOperations::ResetPivot(AActor* Actor)
{
    if (!Actor) return;
    const FScopedTransaction Transaction(NSLOCTEXT("PivotTool","Reset","Reset Pivot"));
    Actor->Modify();
    Actor->SetPivotOffset(FVector::ZeroVector);
    GEditor->RedrawAllViewports();
}

// ── Copy / Paste ──────────────────────────────────────────────────────────────

FVector FPivotOperations::CopyPivot(AActor* Actor, bool bWorldSpace)
{
    if (!Actor) return FVector::ZeroVector;
    FVector LocalOffset = Actor->GetPivotOffset();
    if (bWorldSpace)
    {
        return Actor->GetActorTransform().TransformPosition(LocalOffset);
    }
    return LocalOffset;
}

void FPivotOperations::PastePivot(AActor* Actor, FVector CopiedPivot, bool bWorldSpace)
{
    if (!Actor) return;
    const FScopedTransaction Transaction(NSLOCTEXT("PivotTool","Paste","Paste Pivot"));
    Actor->Modify();

    if (bWorldSpace)
    {
        FVector Local = Actor->GetActorTransform().InverseTransformPosition(CopiedPivot);
        Actor->SetPivotOffset(Local);
    }
    else
    {
        Actor->SetPivotOffset(CopiedPivot);
    }
    GEditor->RedrawAllViewports();
}

// ── Bake ──────────────────────────────────────────────────────────────────────

void FPivotOperations::BakePivot(AActor* Actor,
    bool bKeepActorsInPlace, bool bFreezeRotation, bool bFreezeScale)
{
    if (!Actor) return;

    AStaticMeshActor* SMActor = Cast<AStaticMeshActor>(Actor);
    if (!SMActor) return;

    UStaticMeshComponent* SMComp = SMActor->GetStaticMeshComponent();
    UStaticMesh* StaticMesh = SMComp ? SMComp->GetStaticMesh() : nullptr;
    if (!StaticMesh) return;

    const FScopedTransaction Transaction(NSLOCTEXT("PivotTool","Bake","Bake Pivot into Mesh"));
    StaticMesh->Modify();

    // Зміщення яке треба запекти: pivot у просторі меша
    FVector PivotOffset = Actor->GetPivotOffset();
    // PivotOffset у local-space актора, але для меша треба враховувати компонент
    FTransform CompLocal = SMComp->GetRelativeTransform();
    FVector MeshSpaceOffset = CompLocal.TransformVector(PivotOffset);

    // Отримуємо MeshDescription і зміщуємо всі вершини
    FMeshDescription* MeshDesc = StaticMesh->GetMeshDescription(0);
    if (!MeshDesc) return;

    FStaticMeshAttributes Attributes(*MeshDesc);
    TVertexAttributesRef<FVector3f> Positions =
        Attributes.GetVertexPositions();

    FScopedSlowTask SlowTask(Positions.GetNumElements(),
        NSLOCTEXT("PivotTool","BakingVerts","Baking pivot into mesh vertices..."));
    SlowTask.MakeDialog();

    for (FVertexID VertexID : MeshDesc->Vertices().GetElementIDs())
    {
        SlowTask.EnterProgressFrame();
        Positions[VertexID] -= (FVector3f)MeshSpaceOffset;
    }

    // Якщо FreezeRotation — трансформуємо вершини ще й ротацією
    if (bFreezeRotation)
    {
        FRotator Rotation = Actor->GetActorRotation();
        FQuat RotQuat = Rotation.Quaternion();
        for (FVertexID VertexID : MeshDesc->Vertices().GetElementIDs())
        {
            FVector3f Pos = Positions[VertexID];
            Positions[VertexID] = (FVector3f)RotQuat.RotateVector((FVector)Pos);
        }
    }

    // Фіналізація
    StaticMesh->CommitMeshDescription(0);
    StaticMesh->Build(true);
    StaticMesh->PostEditChange();
    StaticMesh->MarkPackageDirty();

    // Скидаємо pivot offset після запікання
    Actor->Modify();
    Actor->SetPivotOffset(FVector::ZeroVector);

    if (bFreezeRotation)
        Actor->SetActorRotation(FRotator::ZeroRotator);

    GEditor->RedrawAllViewports();
}

// ── Align Actors ──────────────────────────────────────────────────────────────

void FPivotOperations::AlignActors(TArray<AActor*> Actors, int32 Axis, bool bMin)
{
    if (Actors.Num() < 2) return;

    const FScopedTransaction Transaction(NSLOCTEXT("PivotTool","Align","Align Actors"));

    // Знаходимо референсне значення (мін або макс серед усіх)
    float RefValue = bMin ? TNumericLimits<float>::Max() : -TNumericLimits<float>::Max();
    for (AActor* A : Actors)
    {
        FBox Bounds = GetWorldBounds(A);

        float Val = bMin ? Bounds.Min[Axis] : Bounds.Max[Axis];
        if (bMin) RefValue = FMath::Min(RefValue, Val);
        else      RefValue = FMath::Max(RefValue, Val);
    }

    for (AActor* A : Actors)
    {
        A->Modify();
        FBox Bounds = GetWorldBounds(A);
        FVector Loc = A->GetActorLocation();
        float CurrentVal = bMin ? Bounds.Min[Axis] : Bounds.Max[Axis];
        float Delta = RefValue - CurrentVal;
        Loc[Axis] += Delta;
        A->SetActorLocation(Loc);
    }

    GEditor->RedrawAllViewports();
}
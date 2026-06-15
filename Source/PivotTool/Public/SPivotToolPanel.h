#pragma once
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SCheckBox.h"

// Режими вибору точки
enum class EPivotMode : uint8
{
    Center,   // 1 точка — центр
    Face,     // 6 точок — центри граней
    Corner,   // 8 точок — кути
    Edge      // 12 точок — середини ребер
};

// Яка саме точка вибрана (індекс залежить від режиму)
// Для Center: 0
// Для Face:   0=+Z(top), 1=-Z(bot), 2=-X, 3=+X, 4=-Y, 5=+Y
// Для Corner: 0..7 (XYZ комбінації)
// Для Edge:   0..11

class SPivotToolPanel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SPivotToolPanel) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

private:
    // ── Cube preset widget ───────────────────────────────────────────────────
    TSharedRef<SWidget> BuildModeSelector();
    TSharedRef<SWidget> BuildCubePreset();

    // Малює SVG-подібний куб через Slate Custom Painting
    // (використовуємо SImage + OnPaint override через SLeafWidget)
    TSharedRef<SWidget> BuildCubeCanvas();

    // Кнопки режимів
    FReply OnModeClicked(EPivotMode Mode);
    const FSlateBrush* GetModeButtonBrush(EPivotMode Mode) const;

    // Клік по точці на кубі
    FReply OnPresetPointClicked(int32 PointIndex);

    // ── Bottom buttons ───────────────────────────────────────────────────────
    TSharedRef<SWidget> BuildBottomButtons();
    FReply OnSave();
    FReply OnReset();
    FReply OnCopy();
    FReply OnPaste();
    FReply OnBake();

    // ── Options bar ─────────────────────────────────────────────────────────
    TSharedRef<SWidget> BuildOptionsBar();

    // ── State ────────────────────────────────────────────────────────────────
    EPivotMode CurrentMode    = EPivotMode::Face;
    int32      SelectedPoint  = 0;
    bool       bAutoSave      = true;
    bool       bGroupMode     = false;
    bool       bVertexMode    = false;

    FVector    CopiedPivot    = FVector::ZeroVector;

    // ── Helpers ──────────────────────────────────────────────────────────────
    TArray<AActor*> GetSelectedActors() const;

    // Повертає нормалізовані XYZ (0..1) для поточного вибору
    void GetPresetNormalized(float& OutX, float& OutY, float& OutZ) const;

    // Застосовує preset до вибраних акторів
    void ApplyCurrentPreset();

    // Rebuild куб після зміни режиму/точки
    void RefreshCube();

    TSharedPtr<SWidget> CubeContainer;
};

/*// SPivotToolPanel.h
#pragma once
#include "Widgets/SCompoundWidget.h"

class SPivotToolPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPivotToolPanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	// Preset grid
	TSharedRef<SWidget> BuildPresetGrid();
	FReply OnPresetClicked(float XN, float YN, float ZN);

	// Offset section
	TSharedRef<SWidget> BuildOffsetSection();
	FReply OnApplyOffset();
	FReply OnResetPivot();
	FReply OnSetFromGizmo();

	// Bake section
	TSharedRef<SWidget> BuildBakeSection();
	FReply OnBakePivot();

	// Align section
	TSharedRef<SWidget> BuildAlignSection();
	FReply OnAlignActors(int32 Axis, bool bMin);

	// State
	TSharedPtr<SEditableTextBox> OffsetX, OffsetY, OffsetZ;
	bool bWorldSpace = false;
	bool bKeepActorsInPlace = true;
	bool bFreezeRotation = false;
	bool bFreezeScale = false;

	// Clipboard
	FVector CopiedPivot = FVector::ZeroVector;

	TArray<AActor*> GetSelectedActors() const;
};*/
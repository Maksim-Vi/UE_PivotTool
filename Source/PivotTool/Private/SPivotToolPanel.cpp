#include "SPivotToolPanel.h"
#include "PivotOperations.h"

#include "Editor.h"
#include "Selection.h"
#include "Engine/StaticMeshActor.h"

#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"
#include "Rendering/DrawElements.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"

#define LOCTEXT_NAMESPACE "SPivotToolPanel"

// ─────────────────────────────────────────────────────────────────────────────
// SCubeWidget — кастомний Slate-віджет що малює ізометричний куб
// з інтерактивними точками (pivot handles)
// ─────────────────────────────────────────────────────────────────────────────
class SCubeWidget : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCubeWidget)
        : _Mode(EPivotMode::Face)
        , _SelectedPoint(0)
    {}
        SLATE_ATTRIBUTE(EPivotMode, Mode)
        SLATE_ATTRIBUTE(int32,      SelectedPoint)
        SLATE_EVENT(FSimpleDelegate, OnPointClicked) // index передаємо через capture
        SLATE_ARGUMENT(TFunction<void(int32)>, OnPointClickedWithIndex)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs)
    {
        ModeAttr          = InArgs._Mode;
        SelectedPointAttr = InArgs._SelectedPoint;
        OnPointClickedWithIndex = InArgs._OnPointClickedWithIndex;
        HoveredPoint = -1;
    }

    virtual FVector2D ComputeDesiredSize(float) const override
    {
        return FVector2D(160.f, 140.f);
    }

    // ── Малювання ────────────────────────────────────────────────────────────
    virtual int32 OnPaint(const FPaintArgs& Args,
        const FGeometry& AllottedGeometry,
        const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements,
        int32 LayerId,
        const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override
    {
        const FVector2D Size   = AllottedGeometry.GetLocalSize();
        const FVector2D Center = Size * 0.5f;

        // Розмір куба — фіксований щоб не вилазив за межі
        const float W = Size.X * 0.38f; // half-width по X
        const float H = Size.Y * 0.28f; // half-height по Y (вертикаль)
        const float D = Size.X * 0.18f; // глибина (зміщення для ізо-ефекту)

        // Проекція як на референсі: фронтальний куб з невеликим 3D кутом
        // Фронтальна грань пряма, бічні грані під кутом
        // 8 вершин: front face + back face зміщена вгору і вправо
        //   Front: fl=front-left, fr=front-right, br-front-bottom-right тощо
        //   Зміщення для "глибини": вправо на D*0.7, вгору на D*0.5
        const float ox = D * 0.7f;  // offset X для зад. грані (вправо)
        const float oy = D * 0.5f;  // offset Y для зад. грані (вгору)

        // Front face: прямокутник по центру
        FVector2D FL(Center.X - W,       Center.Y - H);       // 0 front-left-top
        FVector2D FR(Center.X + W,       Center.Y - H);       // 1 front-right-top
        FVector2D BR_f(Center.X + W,     Center.Y + H);       // 2 front-right-bot
        FVector2D BL_f(Center.X - W,     Center.Y + H);       // 3 front-left-bot

        // Back face: зміщена вгору-праворуч
        FVector2D FL_b(Center.X - W + ox, Center.Y - H - oy); // 4 back-left-top
        FVector2D FR_b(Center.X + W + ox, Center.Y - H - oy); // 5 back-right-top
        FVector2D BR_b(Center.X + W + ox, Center.Y + H - oy); // 6 back-right-bot
        FVector2D BL_b(Center.X - W + ox, Center.Y + H - oy); // 7 back-left-bot

        // V масив для BuildPoints — порядок відповідає логіці corner/edge
        TArray<FVector2D> V = {FL, FR, FR_b, FL_b, BL_f, BR_f, BR_b, BL_b};
        // V[0]=FL(front-left-top)   V[1]=FR(front-right-top)
        // V[2]=FR_b(back-right-top) V[3]=FL_b(back-left-top)
        // V[4]=BL_f(front-left-bot) V[5]=BR_f(front-right-bot)
        // V[6]=BR_b(back-right-bot) V[7]=BL_b(back-left-bot)

        const FLinearColor ColFaceFront (0.24f, 0.24f, 0.24f, 1.f);
        const FLinearColor ColFaceTop   (0.30f, 0.30f, 0.30f, 1.f);
        const FLinearColor ColFaceRight (0.18f, 0.18f, 0.18f, 1.f);
        const FLinearColor ColEdge      (0.50f, 0.50f, 0.50f, 1.f);
        const FLinearColor ColWire      (0.38f, 0.38f, 0.38f, 0.7f);
        const FLinearColor ColHandle    (0.60f, 0.60f, 0.60f, 1.f);
        const FLinearColor ColSelected  (0.90f, 0.15f, 0.15f, 1.f);
        const FLinearColor ColHovered   (1.00f, 0.60f, 0.10f, 1.f);

        const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

        // ── Scanline fill ─────────────────────────────────────────────────────
        auto FillQuad = [&](FVector2D A, FVector2D B, FVector2D C, FVector2D D2,
                            FLinearColor Col)
        {
            float MinY = FMath::Min(FMath::Min(A.Y, B.Y), FMath::Min(C.Y, D2.Y));
            float MaxY = FMath::Max(FMath::Max(A.Y, B.Y), FMath::Max(C.Y, D2.Y));

            struct FEdge2 { FVector2D P0, P1; };
            TArray<FEdge2> Edges = {{A,B},{B,C},{C,D2},{D2,A}};

            for (float SY = MinY; SY <= MaxY; SY += 1.0f)
            {
                TArray<float> Xs;
                for (const FEdge2& E : Edges)
                {
                    float Ey0 = E.P0.Y, Ey1 = E.P1.Y;
                    if ((Ey0 <= SY && Ey1 > SY) || (Ey1 <= SY && Ey0 > SY))
                    {
                        float T  = (SY - Ey0) / (Ey1 - Ey0);
                        float Ix = E.P0.X + T * (E.P1.X - E.P0.X);
                        Xs.Add(Ix);
                    }
                }
                if (Xs.Num() >= 2)
                {
                    Xs.Sort();
                    TArray<FVector2D> Seg = {FVector2D(Xs[0], SY), FVector2D(Xs.Last(), SY)};
                    FSlateDrawElement::MakeLines(OutDrawElements, LayerId,
                        AllottedGeometry.ToPaintGeometry(), Seg,
                        ESlateDrawEffect::None, Col, false, 1.5f);
                }
            }
        };

        // Верхня грань: FL → FR → FR_b → FL_b
        FillQuad(FL, FR, FR_b, FL_b, ColFaceTop);
        // Права грань: FR → FR_b → BR_b → BR_f
        FillQuad(FR, FR_b, BR_b, BR_f, ColFaceRight);
        // Фронтальна грань: FL → FR → BR_f → BL_f
        FillQuad(FL, FR, BR_f, BL_f, ColFaceFront);
        LayerId++;

        // ── Ребра ─────────────────────────────────────────────────────────────
        auto DrawLine = [&](FVector2D A, FVector2D B, FLinearColor Col, float Thick = 1.2f){
            TArray<FVector2D> Pts = {A, B};
            FSlateDrawElement::MakeLines(OutDrawElements, LayerId,
                AllottedGeometry.ToPaintGeometry(), Pts,
                ESlateDrawEffect::None, Col, true, Thick);
        };

        // Front face
        DrawLine(FL,    FR,    ColEdge);
        DrawLine(FR,    BR_f,  ColEdge);
        DrawLine(BR_f,  BL_f,  ColEdge);
        DrawLine(BL_f,  FL,    ColEdge);
        // Top back
        DrawLine(FL,    FL_b,  ColEdge);
        DrawLine(FR,    FR_b,  ColEdge);
        DrawLine(FL_b,  FR_b,  ColEdge);
        // Right back
        DrawLine(FR_b,  BR_b,  ColEdge);
        DrawLine(BR_f,  BR_b,  ColEdge);
        // Hidden edges (ліва та нижня задня)
        DrawLine(FL_b,  BL_b,  ColWire, 0.6f);
        DrawLine(BL_f,  BL_b,  ColWire, 0.6f);
        DrawLine(BL_b,  BR_b,  ColWire, 0.6f);
        LayerId++;

        // ── Точки (handles) ───────────────────────────────────────────────────
        EPivotMode Mode = ModeAttr.Get();
        int32 Selected  = SelectedPointAttr.Get();

        TArray<FVector2D> Points;
        BuildPoints(Mode, V, Points);

        for (int32 i = 0; i < Points.Num(); i++)
        {
            bool bSel     = (i == Selected);
            bool bHov     = (i == HoveredPoint);
            FLinearColor Col = bSel ? ColSelected : (bHov ? ColHovered : ColHandle);
            float R = bSel ? 5.5f : 4.5f;

            FVector2D TL = Points[i] - FVector2D(R, R);
            FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
                AllottedGeometry.ToPaintGeometry(FVector2D(R*2.f, R*2.f),
                    FSlateLayoutTransform(TL)),
                WhiteBrush, ESlateDrawEffect::None, Col);
        }
        LayerId++;

        return LayerId;
    }

    // ── Мишка ─────────────────────────────────────────────────────────────────
    virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
    {
        FVector2D Local = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
        HoveredPoint = HitTest(MyGeometry, Local);
        return FReply::Handled();
    }

    virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override
    {
        HoveredPoint = -1;
    }

    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
    {
        if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
        {
            FVector2D Local = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
            int32 Hit = HitTest(MyGeometry, Local);
            if (Hit >= 0 && OnPointClickedWithIndex)
            {
                OnPointClickedWithIndex(Hit);
                return FReply::Handled();
            }
        }
        return FReply::Unhandled();
    }

    virtual bool SupportsKeyboardFocus() const override { return false; }

private:
    TAttribute<EPivotMode> ModeAttr;
    TAttribute<int32>      SelectedPointAttr;
    TFunction<void(int32)> OnPointClickedWithIndex;
    mutable int32          HoveredPoint;

    // Будує масив 2D позицій точок для поточного режиму
    // V layout (з OnPaint):
    // V[0]=FL  front-left-top    V[1]=FR  front-right-top
    // V[2]=FR_b back-right-top   V[3]=FL_b back-left-top
    // V[4]=BL_f front-left-bot   V[5]=BR_f front-right-bot
    // V[6]=BR_b back-right-bot   V[7]=BL_b back-left-bot
    void BuildPoints(EPivotMode Mode, const TArray<FVector2D>& V,
                     TArray<FVector2D>& OutPoints) const
    {
        switch (Mode)
        {
        case EPivotMode::Center:
            // idx 0: центр куба
            OutPoints.Add((V[0]+V[1]+V[2]+V[3]+V[4]+V[5]+V[6]+V[7]) / 8.f);
            break;

        case EPivotMode::Face:
            // idx 0: Top    — центр верхньої грані
            OutPoints.Add((V[0]+V[1]+V[2]+V[3]) / 4.f);
            // idx 1: Bottom — центр нижньої грані
            OutPoints.Add((V[4]+V[5]+V[6]+V[7]) / 4.f);
            // idx 2: Front  — центр передньої грані (FL,FR,BR_f,BL_f)
            OutPoints.Add((V[0]+V[1]+V[5]+V[4]) / 4.f);
            // idx 3: Back   — центр задньої грані (FL_b,FR_b,BR_b,BL_b)
            OutPoints.Add((V[3]+V[2]+V[6]+V[7]) / 4.f);
            // idx 4: Left   — центр лівої грані (FL,FL_b,BL_b,BL_f)
            OutPoints.Add((V[0]+V[3]+V[7]+V[4]) / 4.f);
            // idx 5: Right  — центр правої грані (FR,FR_b,BR_b,BR_f)
            OutPoints.Add((V[1]+V[2]+V[6]+V[5]) / 4.f);
            break;

        case EPivotMode::Corner:
            // idx 0..7: вершини в порядку V
            // Front-top: FL(0), FR(1)
            // Back-top:  FR_b(2), FL_b(3)
            // Front-bot: BL_f(4), BR_f(5)
            // Back-bot:  BR_b(6), BL_b(7)
            for (const FVector2D& Pt : V)
                OutPoints.Add(Pt);
            break;

        case EPivotMode::Edge:
            // 12 середин ребер — топ, бот, вертикальні
            // Top edges (4)
            OutPoints.Add((V[0]+V[1]) / 2.f); // 0: top-front
            OutPoints.Add((V[1]+V[2]) / 2.f); // 1: top-right
            OutPoints.Add((V[2]+V[3]) / 2.f); // 2: top-back
            OutPoints.Add((V[3]+V[0]) / 2.f); // 3: top-left
            // Bottom edges (4)
            OutPoints.Add((V[4]+V[5]) / 2.f); // 4: bot-front
            OutPoints.Add((V[5]+V[6]) / 2.f); // 5: bot-right
            OutPoints.Add((V[6]+V[7]) / 2.f); // 6: bot-back
            OutPoints.Add((V[7]+V[4]) / 2.f); // 7: bot-left
            // Vertical edges (4)
            OutPoints.Add((V[0]+V[4]) / 2.f); // 8:  front-left
            OutPoints.Add((V[1]+V[5]) / 2.f); // 9:  front-right
            OutPoints.Add((V[2]+V[6]) / 2.f); // 10: back-right
            OutPoints.Add((V[3]+V[7]) / 2.f); // 11: back-left
            break;
        }
    }

    int32 HitTest(const FGeometry& MyGeometry, FVector2D LocalPos) const
    {
        const FVector2D Size   = MyGeometry.GetLocalSize();
        const FVector2D Center = Size * 0.5f;
        const float W  = Size.X * 0.38f;
        const float H  = Size.Y * 0.28f;
        const float D  = Size.X * 0.18f;
        const float ox = D * 0.7f;
        const float oy = D * 0.5f;

        FVector2D FL  (Center.X - W,       Center.Y - H);
        FVector2D FR  (Center.X + W,       Center.Y - H);
        FVector2D BR_f(Center.X + W,       Center.Y + H);
        FVector2D BL_f(Center.X - W,       Center.Y + H);
        FVector2D FL_b(Center.X - W + ox,  Center.Y - H - oy);
        FVector2D FR_b(Center.X + W + ox,  Center.Y - H - oy);
        FVector2D BR_b(Center.X + W + ox,  Center.Y + H - oy);
        FVector2D BL_b(Center.X - W + ox,  Center.Y + H - oy);

        TArray<FVector2D> V = {FL, FR, FR_b, FL_b, BL_f, BR_f, BR_b, BL_b};

        TArray<FVector2D> Points;
        BuildPoints(ModeAttr.Get(), V, Points);

        const float HitRadius = 14.f; // більший радіус — легше клікати
        int32 BestIdx = -1;
        float BestDist = HitRadius;
        for (int32 i = 0; i < Points.Num(); i++)
        {
            float Dist = FVector2D::Distance(Points[i], LocalPos);
            if (Dist < BestDist)
            {
                BestDist = Dist;
                BestIdx  = i;
            }
        }
        return BestIdx;
    }
};

// ─────────────────────────────────────────────────────────────────────────────
// SPivotToolPanel::Construct
// ─────────────────────────────────────────────────────────────────────────────
void SPivotToolPanel::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SNew(SBorder)
        .BorderImage(FCoreStyle::Get().GetBrush("ToolPanel.GroupBorder"))
        .Padding(0)
        [
            SNew(SVerticalBox)

            // ── Options bar: AutoSave | Group Mode | Vertex Mode ─────────────
            + SVerticalBox::Slot()
            .AutoHeight()
            [
                BuildOptionsBar()
            ]

            // ── Куб з вибором точок ──────────────────────────────────────────
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(8, 8, 8, 4)
            [
                BuildModeSelector()
            ]

            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(8, 0, 8, 8)
            [
                BuildCubePreset()
            ]

            // ── Розділювач ───────────────────────────────────────────────────
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0, 8, 0, 0)
            [
                SNew(SSeparator)
                .Thickness(1.f)
            ]

            // ── Bottom buttons: Save | Reset | Copy | Paste | Bake ───────────
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(4, 6, 4, 6)
            [
                BuildBottomButtons()
            ]
        ]
    ];
}

// ─────────────────────────────────────────────────────────────────────────────
// Options bar
// ─────────────────────────────────────────────────────────────────────────────
TSharedRef<SWidget> SPivotToolPanel::BuildOptionsBar()
{
    // Стиль активної кнопки (жовтий як в прикладі)
    auto MakeOptionBtn = [this](FText Label,
                                TFunction<bool()> IsActive,
                                TFunction<FReply()> OnClick) -> TSharedRef<SWidget>
    {
        return SNew(SButton)
            .ButtonColorAndOpacity_Lambda([IsActive]() -> FSlateColor {
                return IsActive()
                    ? FLinearColor(0.85f, 0.62f, 0.0f, 1.f)   // жовтий
                    : FLinearColor(0.18f, 0.18f, 0.18f, 1.f);  // темний
            })
            .ForegroundColor_Lambda([IsActive]() -> FSlateColor {
                return IsActive()
                    ? FLinearColor(0.05f, 0.05f, 0.05f, 1.f)
                    : FLinearColor(0.75f, 0.75f, 0.75f, 1.f);
            })
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            .ContentPadding(FMargin(6.f, 5.f))
            .OnClicked_Lambda([OnClick]() { return OnClick(); })
            [
                SNew(STextBlock)
                .Text(Label)
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                .ColorAndOpacity_Lambda([IsActive]() -> FSlateColor {
                    return IsActive()
                        ? FLinearColor(0.05f, 0.05f, 0.05f, 1.f)
                        : FLinearColor(0.75f, 0.75f, 0.75f, 1.f);
                })
            ];
    };

    return SNew(SHorizontalBox)

        // Auto Save
        + SHorizontalBox::Slot()
        .FillWidth(1.f)
        [
            MakeOptionBtn(
                LOCTEXT("AutoSave", "Auto Save"),
                [this]{ return bAutoSave; },
                [this]() -> FReply { bAutoSave = !bAutoSave; return FReply::Handled(); }
            )
        ]

        // Group Mode
        + SHorizontalBox::Slot()
        .FillWidth(1.f)
        [
            MakeOptionBtn(
                LOCTEXT("GroupMode", "Group Mode"),
                [this]{ return bGroupMode; },
                [this]() -> FReply { bGroupMode = !bGroupMode; return FReply::Handled(); }
            )
        ]

        // Vertex Mode
        + SHorizontalBox::Slot()
        .FillWidth(1.f)
        [
            MakeOptionBtn(
                LOCTEXT("VertexMode", "Vertex Mode"),
                [this]{ return bVertexMode; },
                [this]() -> FReply { bVertexMode = !bVertexMode; return FReply::Handled(); }
            )
        ];
}

// ─────────────────────────────────────────────────────────────────────────────
// Mode selector: Center | Face | Corner | Edge
// ─────────────────────────────────────────────────────────────────────────────
TSharedRef<SWidget> SPivotToolPanel::BuildModeSelector()
{
    struct FModeBtn { FText Label; EPivotMode Mode; };
    TArray<FModeBtn> Modes = {
        { LOCTEXT("ModeCenter", "Center"), EPivotMode::Center },
        { LOCTEXT("ModeFace",   "Face"),   EPivotMode::Face   },
        { LOCTEXT("ModeCorner", "Corner"), EPivotMode::Corner },
        { LOCTEXT("ModeEdge",   "Edge"),   EPivotMode::Edge   },
    };

    TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
    for (const FModeBtn& M : Modes)
    {
        EPivotMode Mode = M.Mode;
        Row->AddSlot()
        .FillWidth(1.f)
        .Padding(2.f, 0.f)
        [
            SNew(SButton)
            .ButtonColorAndOpacity_Lambda([this, Mode]() -> FSlateColor {
                return (CurrentMode == Mode)
                    ? FLinearColor(0.65f, 0.47f, 0.0f, 1.f)   // жовтий активний
                    : FLinearColor(0.15f, 0.15f, 0.15f, 1.f); // темний неактивний
            })
            .HAlign(HAlign_Center)
            .ContentPadding(FMargin(4.f, 5.f))
            .OnClicked_Lambda([this, Mode]() -> FReply {
                CurrentMode   = Mode;
                SelectedPoint = 0;
                ApplyCurrentPreset();
                return FReply::Handled();
            })
            [
                SNew(STextBlock)
                .Text(M.Label)
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                .ColorAndOpacity_Lambda([this, Mode]() -> FSlateColor {
                    return (CurrentMode == Mode)
                        ? FLinearColor(1.f, 1.f, 1.f, 1.f)
                        : FLinearColor(0.65f, 0.65f, 0.65f, 1.f);
                })
            ]
        ];
    }
    return Row;
}

// ─────────────────────────────────────────────────────────────────────────────
// Cube preset — 4 куби (по одному на режим) або один активний куб
// Показуємо один великий куб + мітку поточного режиму
// ─────────────────────────────────────────────────────────────────────────────
TSharedRef<SWidget> SPivotToolPanel::BuildCubePreset()
{
    return SNew(SBox)
    .HAlign(HAlign_Center)
    .Padding(FMargin(8.f, 6.f))
    [
        SNew(SBox)
        .WidthOverride(180.f)
        .HeightOverride(140.f)
        [
            SNew(SCubeWidget)
            .Mode_Lambda([this]{ return CurrentMode; })
            .SelectedPoint_Lambda([this]{ return SelectedPoint; })
            .OnPointClickedWithIndex([this](int32 Idx){
                SelectedPoint = Idx;
                ApplyCurrentPreset();
            })
        ]
    ];
}

// ─────────────────────────────────────────────────────────────────────────────
// Bottom buttons
// ─────────────────────────────────────────────────────────────────────────────
TSharedRef<SWidget> SPivotToolPanel::BuildBottomButtons()
{
    auto MakeBtn = [](FText Label, FOnClicked OnClick) -> TSharedRef<SWidget> {
        return SNew(SButton)
            .ButtonColorAndOpacity(FLinearColor(0.20f, 0.20f, 0.20f, 1.f))
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            .ContentPadding(FMargin(4.f, 5.f))
            .OnClicked(OnClick)
            [
                SNew(STextBlock)
                .Text(Label)
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                .ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f, 1.f))
            ];
    };

    return SNew(SUniformGridPanel)
    .SlotPadding(FMargin(3.f, 2.f))

    + SUniformGridPanel::Slot(0, 0)
    [ MakeBtn(LOCTEXT("Save","Save"),   FOnClicked::CreateSP(this, &SPivotToolPanel::OnSave))  ]

    + SUniformGridPanel::Slot(1, 0)
    [ MakeBtn(LOCTEXT("Reset","Reset"), FOnClicked::CreateSP(this, &SPivotToolPanel::OnReset)) ]

    + SUniformGridPanel::Slot(2, 0)
    [ MakeBtn(LOCTEXT("Copy","Copy"),   FOnClicked::CreateSP(this, &SPivotToolPanel::OnCopy))  ]

    + SUniformGridPanel::Slot(3, 0)
    [ MakeBtn(LOCTEXT("Paste","Paste"), FOnClicked::CreateSP(this, &SPivotToolPanel::OnPaste)) ]

    + SUniformGridPanel::Slot(4, 0)
    [ MakeBtn(LOCTEXT("Bake","Bake"),   FOnClicked::CreateSP(this, &SPivotToolPanel::OnBake))  ];
}

// ─────────────────────────────────────────────────────────────────────────────
// Pivot logic — конвертація режиму/точки в нормалізовані XYZ (0..1)
// ─────────────────────────────────────────────────────────────────────────────
void SPivotToolPanel::GetPresetNormalized(float& X, float& Y, float& Z) const
{
    X = Y = Z = 0.5f;

    switch (CurrentMode)
    {
    case EPivotMode::Center:
        X = Y = Z = 0.5f;
        break;

    case EPivotMode::Face:
        // Порядок ТОЧНО як у BuildPoints Face:
        // 0=Top, 1=Bottom, 2=Front, 3=Back, 4=Left, 5=Right
        // UE World: X=вперед, Y=вправо, Z=вгору
        switch (SelectedPoint)
        {
        case 0: X=0.5f; Y=0.5f; Z=1.0f; break; // Top    +Z
        case 1: X=0.5f; Y=0.5f; Z=0.0f; break; // Bottom -Z
        case 2: X=1.0f; Y=0.5f; Z=0.5f; break; // Front  +X
        case 3: X=0.0f; Y=0.5f; Z=0.5f; break; // Back   -X
        case 4: X=0.5f; Y=0.0f; Z=0.5f; break; // Left   -Y
        case 5: X=0.5f; Y=1.0f; Z=0.5f; break; // Right  +Y
        }
        break;

    case EPivotMode::Corner:
        // V[0]=FL front-left-top   V[1]=FR front-right-top
        // V[2]=FR_b back-right-top V[3]=FL_b back-left-top
        // V[4]=BL_f front-left-bot V[5]=BR_f front-right-bot
        // V[6]=BR_b back-right-bot V[7]=BL_b back-left-bot
        // X:front=1,back=0 | Y:right=1,left=0 | Z:top=1,bot=0
        {
            const float cx[] = {1,1,0,0, 1,1,0,0};
            const float cy[] = {0,1,1,0, 0,1,1,0};
            const float cz[] = {1,1,1,1, 0,0,0,0};
            int32 i = FMath::Clamp(SelectedPoint, 0, 7);
            X = cx[i]; Y = cy[i]; Z = cz[i];
        }
        break;

    case EPivotMode::Edge:
        // 0=top-front, 1=top-right, 2=top-back,  3=top-left
        // 4=bot-front, 5=bot-right, 6=bot-back,  7=bot-left
        // 8=front-left, 9=front-right, 10=back-right, 11=back-left
        {
            const float ex[] = {1,0.5f,0,0.5f, 1,0.5f,0,0.5f, 1,  1,  0,  0  };
            const float ey[] = {0.5f,1,0.5f,0, 0.5f,1,0.5f,0, 0,  1,  1,  0  };
            const float ez[] = {1,  1,  1,  1,  0,  0,  0,  0, 0.5f,0.5f,0.5f,0.5f};
            int32 i = FMath::Clamp(SelectedPoint, 0, 11);
            X = ex[i]; Y = ey[i]; Z = ez[i];
        }
        break;
    }
}

void SPivotToolPanel::ApplyCurrentPreset()
{
    TArray<AActor*> Actors = GetSelectedActors();
    if (Actors.IsEmpty()) return;

    float X, Y, Z;
    GetPresetNormalized(X, Y, Z);

    const FScopedTransaction Transaction(
        NSLOCTEXT("PivotTool", "ApplyPreset", "Apply Pivot Preset"));

    if (bGroupMode && Actors.Num() > 1)
    {
        // Для групи — використовуємо world space bounds (тут все правильно)
        FBox GroupWorldBox(ForceInit);
        for (AActor* A : Actors)
        {
            FVector O, E;
            A->GetActorBounds(false, O, E);
            GroupWorldBox += FBox(O - E, O + E);
        }

        FVector WorldTarget(
            FMath::Lerp(GroupWorldBox.Min.X, GroupWorldBox.Max.X, X),
            FMath::Lerp(GroupWorldBox.Min.Y, GroupWorldBox.Max.Y, Y),
            FMath::Lerp(GroupWorldBox.Min.Z, GroupWorldBox.Max.Z, Z)
        );

        for (AActor* A : Actors)
        {
            A->Modify();
            // InverseTransformPosition — конвертуємо world point → actor local space
            FVector LocalOffset = A->GetActorTransform().InverseTransformPosition(WorldTarget);
            A->SetPivotOffset(LocalOffset);
        }
    }
    else
    {
        for (AActor* A : Actors)
        {
            A->Modify();

            FBox LocalBox = FPivotOperations::GetLocalBounds(A);
            if (!LocalBox.IsValid) continue;

            // Точка у actor local space
            FVector LocalTarget(
                FMath::Lerp(LocalBox.Min.X, LocalBox.Max.X, X),
                FMath::Lerp(LocalBox.Min.Y, LocalBox.Max.Y, Y),
                FMath::Lerp(LocalBox.Min.Z, LocalBox.Max.Z, Z)
            );

            // SetPivotOffset приймає local space offset відносно actor origin
            A->SetPivotOffset(LocalTarget);
        }
    }

    GEditor->NoteSelectionChange();
    GEditor->RedrawAllViewports();
}

/*void SPivotToolPanel::ApplyCurrentPreset()
{
    TArray<AActor*> Actors = GetSelectedActors();
    if (Actors.IsEmpty()) return;

    float X, Y, Z;
    GetPresetNormalized(X, Y, Z);

    const FScopedTransaction Transaction(
        NSLOCTEXT("PivotTool", "ApplyPreset", "Apply Pivot Preset"));

    // Хелпер: повертає unrotated local box актора
    // Тимчасово скидає rotation, бере bounds, повертає назад
    auto GetUnrotatedLocalBox = [](AActor* A) -> FBox
    {
        FQuat SavedQuat = A->GetActorQuat();
        A->SetActorRotation(FRotator::ZeroRotator);

        FVector O, E;
        A->GetActorBounds(false, O, E);
        FBox LocalBox(O - E, O + E);

        A->SetActorRotation(SavedQuat.Rotator());
        return LocalBox;
    };

    if (bGroupMode && Actors.Num() > 1)
    {
        FBox GroupWorldBox(ForceInit);
        for (AActor* A : Actors)
        {
            // GetUnrotatedLocalBox повертає world-space box без rotation
            // просто додаємо його напряму в групповий box
            FBox UnrotatedBox = GetUnrotatedLocalBox(A);
            GroupWorldBox += UnrotatedBox;
        }

        FVector WorldTarget(
            FMath::Lerp(GroupWorldBox.Min.X, GroupWorldBox.Max.X, X),
            FMath::Lerp(GroupWorldBox.Min.Y, GroupWorldBox.Max.Y, Y),
            FMath::Lerp(GroupWorldBox.Min.Z, GroupWorldBox.Max.Z, Z)
        );

        for (AActor* A : Actors)
        {
            A->Modify();
            FVector PivotOffset = WorldTarget - A->GetActorLocation();
            A->SetPivotOffset(PivotOffset);
        }
    }
    else
    {
        for (AActor* A : Actors)
        {
            A->Modify();

            FVector ActorLocation = A->GetActorLocation();
            FQuat   ActorQuat     = A->GetActorQuat();

            FBox LocalBox = GetUnrotatedLocalBox(A);

            // Точка у unrotated world space
            FVector UnrotatedTarget(
                FMath::Lerp(LocalBox.Min.X, LocalBox.Max.X, X),
                FMath::Lerp(LocalBox.Min.Y, LocalBox.Max.Y, Y),
                FMath::Lerp(LocalBox.Min.Z, LocalBox.Max.Z, Z)
            );

            // Offset від actor location в unrotated space
            FVector PivotOffset = UnrotatedTarget - ActorLocation;

            A->SetPivotOffset(PivotOffset);
        }
    }

    GEditor->NoteSelectionChange();
    GEditor->RedrawAllViewports();
}*/

// ─────────────────────────────────────────────────────────────────────────────
// Bottom button handlers
// ─────────────────────────────────────────────────────────────────────────────
FReply SPivotToolPanel::OnSave()
{
    // Явно застосовуємо поточний preset і оновлюємо viewport
    ApplyCurrentPreset();
    return FReply::Handled();
}

FReply SPivotToolPanel::OnReset()
{
    const FScopedTransaction Transaction(
        NSLOCTEXT("PivotTool", "ResetPivot", "Reset Pivot"));
    for (AActor* A : GetSelectedActors())
    {
        A->Modify();
        FPivotOperations::ResetPivot(A);
    }
    GEditor->NoteSelectionChange();
    GEditor->RedrawAllViewports();
    return FReply::Handled();
}

FReply SPivotToolPanel::OnCopy()
{
    TArray<AActor*> Actors = GetSelectedActors();
    if (!Actors.IsEmpty())
        CopiedPivot = FPivotOperations::CopyPivot(Actors[0], false);
    return FReply::Handled();
}

FReply SPivotToolPanel::OnPaste()
{
    for (AActor* A : GetSelectedActors())
        FPivotOperations::PastePivot(A, CopiedPivot, false);
    GEditor->NoteSelectionChange();
    GEditor->RedrawAllViewports();
    return FReply::Handled();
}

FReply SPivotToolPanel::OnBake()
{
    for (AActor* A : GetSelectedActors())
        FPivotOperations::BakePivot(A, true, false, false);
    return FReply::Handled();
}

// ─────────────────────────────────────────────────────────────────────────────
// Helpers
// ─────────────────────────────────────────────────────────────────────────────
TArray<AActor*> SPivotToolPanel::GetSelectedActors() const
{
    TArray<AActor*> Result;
    GEditor->GetSelectedActors()->GetSelectedObjects<AActor>(Result);
    return Result;
}

void SPivotToolPanel::RefreshCube()
{
    // SLeafWidget перемальовується автоматично через Invalidate
}

#undef LOCTEXT_NAMESPACE
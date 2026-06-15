// PivotToolEditorModule.cpp
#include "PivotToolEditorModule.h"

#include "EditorStyleSet.h"
#include "SPivotToolPanel.h"
#include "LevelEditor.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"

#define LOCTEXT_NAMESPACE "PivotToolEditor"
static const FName PivotToolTabName("PivotTool");

// ─── Commands ───────────────────────────────────────────────────────────────
FPivotToolCommands::FPivotToolCommands()
    : TCommands<FPivotToolCommands>(
        TEXT("PivotTool"),
        LOCTEXT("PivotToolCmds", "Pivot Tool"),
        NAME_None,
        FAppStyle::GetAppStyleSetName())
{}

void FPivotToolCommands::RegisterCommands()
{
    UI_COMMAND(OpenPivotTool, "Pivot Tool", "Open the Pivot Tool panel",
        EUserInterfaceActionType::Button, FInputChord());
    UI_COMMAND(ResetPivot, "Reset Pivot", "Reset pivot to actor origin",
        EUserInterfaceActionType::Button, FInputChord());
    UI_COMMAND(BakePivot, "Bake Pivot", "Bake pivot into static mesh",
        EUserInterfaceActionType::Button, FInputChord());
}

// ─── Module ─────────────────────────────────────────────────────────────────
void FPivotToolEditorModule::ShutdownModule()
{
    UToolMenus::UnRegisterStartupCallback(this);
    UToolMenus::UnregisterOwner(this);
    FPivotToolCommands::Unregister();
    FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(PivotToolTabName);
}

void FPivotToolEditorModule::StartupModule()
{
    FPivotToolCommands::Register();

    // Реєструємо таб
    FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
        FName("PivotTool"),
        FOnSpawnTab::CreateRaw(this, &FPivotToolEditorModule::SpawnPivotToolTab))
        .SetDisplayName(LOCTEXT("TabTitle", "Pivot Tool"))
        .SetMenuType(ETabSpawnerMenuType::Hidden);

    // ПРАВИЛЬНО — через callback коли UToolMenus вже готовий
    UToolMenus::RegisterStartupCallback(
        FSimpleMulticastDelegate::FDelegate::CreateRaw(
            this, &FPivotToolEditorModule::RegisterMenus));
}

void FPivotToolEditorModule::RegisterMenus()
{
    FToolMenuOwnerScoped OwnerScoped(this);

    UToolMenu* Menu = UToolMenus::Get()->ExtendMenu(
        "LevelEditor.MainMenu.Tools");

    FToolMenuSection& Section = Menu->FindOrAddSection(
        "PivotToolSection");

    Section.AddMenuEntry(
        NAME_None,
        LOCTEXT("MenuLabel", "Pivot Tool"),
        LOCTEXT("MenuTip",   "Open the Pivot Tool panel"),
        FSlateIcon(),
        FUIAction(FExecuteAction::CreateLambda([]()
        {
            FGlobalTabmanager::Get()->TryInvokeTab(FTabId("PivotTool"));
        }))
    );
}

TSharedRef<SDockTab> FPivotToolEditorModule::SpawnPivotToolTab(const FSpawnTabArgs& Args)
{
    return SNew(SDockTab)
        .TabRole(ETabRole::NomadTab)
        [
            SNew(SPivotToolPanel)
        ];
}

IMPLEMENT_MODULE(FPivotToolEditorModule, PivotTool)
#undef LOCTEXT_NAMESPACE
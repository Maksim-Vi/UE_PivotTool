// PivotToolEditorModule.h
#pragma once
#include "Modules/ModuleManager.h"
#include "Framework/Commands/Commands.h"

// ─── Commands ───────────────────────────────────────────────────────────────
class FPivotToolCommands : public TCommands<FPivotToolCommands>
{
public:
	FPivotToolCommands();
	virtual void RegisterCommands() override;

	TSharedPtr<FUICommandInfo> OpenPivotTool;
	TSharedPtr<FUICommandInfo> ResetPivot;
	TSharedPtr<FUICommandInfo> BakePivot;
};

// ─── Module ─────────────────────────────────────────────────────────────────
class FPivotToolEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void RegisterMenus();
	TSharedRef<SDockTab> SpawnPivotToolTab(const FSpawnTabArgs& Args);

	TSharedPtr<FUICommandList> CommandList;
	TSharedPtr<class FTabManager> TabManager;
};
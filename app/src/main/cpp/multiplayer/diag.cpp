#include "diag.h"

RenderBreadcrumb_t g_RenderBreadcrumb = {0};

void Diag_Init() {}
void Diag_Breadcrumb(const char* tag) { (void)tag; }
void Diag_HookLog(const char* name, void* addr, bool success) { (void)name; (void)addr; (void)success; }
void Diag_LogInvalidMesh(uint32_t modelIndex, const char* reason) { (void)modelIndex; (void)reason; }

bool Diag_IsNoHookPipelines() { return false; }
bool Diag_IsNoWeaponHooks()   { return false; }
bool Diag_IsNoRadarSync()     { return false; }
bool Diag_IsNoChatTouch()     { return false; }
bool Diag_IsNoChat()          { return false; }
bool Diag_IsNoMoneySync()     { return false; }
bool Diag_IsNoWeaponHud()     { return false; }
bool Diag_IsNoPerfLogger()    { return false; }

//
// Created by x1y2z on 11.01.2023.
//

#include "TextureDatabaseRuntime.h"
#include "../vendor/armhook/patch.h"

TextureDatabaseRuntime* TextureDatabaseRuntime::Load(const char *withName, bool fullyLoad, TextureDatabaseFormat forcedFormat)
{
    return CHook::CallFunction<TextureDatabaseRuntime*>(g_libGTASA + (VER_x32 ? 0x001EA864 + 1 : 0x28771C), withName, fullyLoad, forcedFormat);
}

void TextureDatabaseRuntime::Register(TextureDatabaseRuntime *toRegister) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x1E9B48 + 1 : 0x2865D8), toRegister);
//    if (std::find(registered.dataPtr, registered.dataPtr + registered.numEntries, toRegister) != registered.dataPtr + registered.numEntries) {
//        return; // ��� ���������������, �������
//    }
//
//    if (registered.numAlloced < registered.numEntries + 1) {
//        size_t newAlloc = ((3 * (registered.numEntries + 1)) >> 1) + 3;
//        TextureDatabaseRuntime** newData = static_cast<TextureDatabaseRuntime**>(malloc(sizeof(TextureDatabaseRuntime*) * newAlloc));
//
//        if (registered.dataPtr) {
//            std::memcpy(newData, registered.dataPtr, sizeof(TextureDatabaseRuntime*) * registered.numEntries);
//            free(registered.dataPtr);
//        }
//
//        registered.dataPtr = newData;
//        registered.numAlloced = newAlloc;
//    }
//
//    registered.dataPtr[registered.numEntries++] = toRegister;
}

void TextureDatabaseRuntime::Unregister(TextureDatabaseRuntime *toUnregister) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x1E9C00 + 1 : 0x2866A4), toUnregister);
}

// The game's own "registered" list is referenced through a pointer slot in libGTASA
// (the same slot the commented-out InjectHooks used to overwrite).
static TDBArray<TextureDatabaseRuntime*>* GetGameRegisteredList()
{
    auto slot = reinterpret_cast<TDBArray<TextureDatabaseRuntime*>**>(g_libGTASA + (VER_x32 ? 0x679E70 : 0x851CF8));
    auto list = *slot;
    if (!list) return nullptr;

    // sanity checks: if anything looks wrong, report "unknown"
    if (list->numEntries > list->numAlloced || list->numEntries > 256) return nullptr;
    if (list->numEntries > 0 && !list->dataPtr) return nullptr;
    return list;
}

bool TextureDatabaseRuntime::IsRegistered(TextureDatabaseRuntime *db) {
    auto list = GetGameRegisteredList();
    if (!list) return true; // unknown -> assume registered (never unregister)

    for (unsigned int i = 0; i < list->numEntries; ++i) {
        if (list->dataPtr[i] == db) return true;
    }
    return false;
}

bool TextureDatabaseRuntime::RegisterScoped(TextureDatabaseRuntime *db) {
    if (!db) return false;

    auto list = GetGameRegisteredList();
    if (list) {
        for (unsigned int i = 0; i < list->numEntries; ++i) {
            if (list->dataPtr[i] == db) return false; // game registered it: not ours, leave it alone
        }
    }

    Register(db);

    // Only claim ownership if we could verify it was NOT registered before.
    // If the list could not be read we return false -> it will never be unregistered.
    return list != nullptr;
}

void TextureDatabaseRuntime::UnregisterScoped(TextureDatabaseRuntime *db, bool weRegistered) {
    if (db && weRegistered) Unregister(db);
}

RwTexture* TextureDatabaseRuntime::GetTexture(const char *name) {
    return ((RwTexture*(*)(const char*))(g_libGTASA + (VER_x32 ? 0x001E9C64 + 1 : 0x286718)))(name);
}

void TextureDatabaseRuntime::UpdateStreaming(float deltaTime, bool flush) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x1E9518 + 1 : 0x285DBC), deltaTime, flush);
}

TextureDatabaseRuntime* TextureDatabaseRuntime::GetDatabase(const char *dbName) {
    return CHook::CallFunction<TextureDatabaseRuntime*>(g_libGTASA + (VER_x32 ? 0x1EAC0C + 1 : 0x287AF4), dbName);
//    for (unsigned int i = 0; i < TextureDatabaseRuntime::loaded.numEntries; ++i) {
//        TextureDatabaseRuntime *currentDatabase = TextureDatabaseRuntime::loaded.dataPtr[i];
//        if (strcmp(currentDatabase->name, dbName) == 0) {
//            return currentDatabase;
//        }
//    }
//
//    return nullptr;
}

namespace {
void (*registerDatabase)(TextureDatabaseRuntime*) = nullptr;

void RegisterValidDatabase(TextureDatabaseRuntime* db) {
    // The mobile specular material reader registers optional databases by name.
    // Register(nullptr) inserts a null entry which GetEntry later dereferences.
    if (!db) return;
    registerDatabase(db);
}
}

void TextureDatabaseRuntime::InjectHooks() {
    CHook::InlineHook("_ZN22TextureDatabaseRuntime8RegisterEPS_",
                      &RegisterValidDatabase, &registerDatabase);
//    CHook::Write(g_libGTASA + (VER_x32 ? 0x675FCC : 0x84A020), &detailTextures);
//    CHook::Write(g_libGTASA + (VER_x32 ? 0x676720 : 0x84AEB0), &storedTexels);
//    CHook::Write(g_libGTASA + (VER_x32 ? 0x679768 : 0x850EE8), &loaded);
//    CHook::Write(g_libGTASA + (VER_x32 ? 0x679E70 : 0x851CF8), &registered);
}

RwBool TextureAnnihilate(RwTexture *texture) {
    return CHook::CallFunction<RwBool>(g_libGTASA + (VER_x32 ? 0x1DB33C + 1 : 0x273A1C), texture);
}

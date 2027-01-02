#include "ScrapModels.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"

namespace
{
	const TCHAR* const Names[] = {
#define SCRAP_ENTRY(Name) TEXT(#Name),
		SCRAP_MODELS(SCRAP_ENTRY)
#undef SCRAP_ENTRY
	};
}

const TCHAR* ScrapModels::Name(EScrapModel Model) { return Model < EScrapModel::Count ? Names[static_cast<int32>(Model)] : TEXT(""); }

EScrapModel ScrapModels::Find(const FString& Name)
{
	for (int32 i = 0; i < UE_ARRAY_COUNT(Names); ++i)
		if (Name == Names[i]) return static_cast<EScrapModel>(i);
	return EScrapModel::None;
}

UStaticMesh* ScrapModels::Load(const TCHAR* Name)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/SM_%s.SM_%s"), Name, Name));
}

UStaticMesh* ScrapModels::LoadFor(const FString& Prefix, const TCHAR* Name)
{
	const FString Own = Prefix + Name;
	return !Prefix.IsEmpty() && FPackageName::DoesPackageExist(TEXT("/Game/Models/SM_") + Own) ? Load(*Own) : Load(Name);
}

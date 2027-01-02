#include "ScrapUpdate.h"
#include "Dom/JsonObject.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScrapBalance.h"
#include "Scrapheart.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FString Found;
	bool bAsked = false;

	void Take(FString Version)
	{
		Version.RemoveFromStart(TEXT("v"));
		// Only ever a short number, whatever the answer was.
		if (Version.Len() > 12 || !ScrapUpdate::IsNewer(Version, UScrapBalance::GetVersion())) return;
		for (const TCHAR C : Version)
			if (!FChar::IsDigit(C) && C != TEXT('.')) return;
		Found = Version;
	}
}

const FString& ScrapUpdate::Newer() { return Found; }

void ScrapUpdate::OpenDownloads() { FPlatformProcess::LaunchURL(TEXT("https://github.com/duelmj/Brotato-2/releases/latest"), nullptr, nullptr); }

bool ScrapUpdate::IsNewer(const FString& Version, const FString& Than)
{
	TArray<FString> A, B;
	Version.ParseIntoArray(A, TEXT("."));
	Than.ParseIntoArray(B, TEXT("."));
	for (int32 i = 0; i < FMath::Max(A.Num(), B.Num()); ++i)
	{
		const int32 X = A.IsValidIndex(i) ? FCString::Atoi(*A[i]) : 0, Y = B.IsValidIndex(i) ? FCString::Atoi(*B[i]) : 0;
		if (X != Y) return X > Y;
	}
	return false;
}

void ScrapUpdate::Check()
{
	if (bAsked) return;
	bAsked = true;
	// Tests say what the newest version is, and never go online.
	if (FString Given; FParse::Value(FCommandLine::Get(), TEXT("ScrapLatest="), Given))
	{
		Take(Given);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("ScrapBot"))) return;
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Ask = FHttpModule::Get().CreateRequest();
	Ask->SetURL(TEXT("https://api.github.com/repos/duelmj/Brotato-2/releases/latest"));
	Ask->SetHeader(TEXT("User-Agent"), TEXT("RiseOfTheClankers"));
	Ask->SetHeader(TEXT("Accept"), TEXT("application/vnd.github+json"));
	Ask->SetTimeout(10.f);
	Ask->OnProcessRequestComplete().BindLambda([](FHttpRequestPtr, FHttpResponsePtr Answer, bool bWorked)
	{
		if (!bWorked || !Answer || Answer->GetResponseCode() != 200) return;
		TSharedPtr<FJsonObject> Json;
		FString Tag;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Answer->GetContentAsString()), Json) && Json &&
			Json->TryGetStringField(TEXT("tag_name"), Tag))
			Take(Tag);
		UE_LOG(LogScrap, Display, TEXT("Newest version: %s"), *Tag);
	});
	Ask->ProcessRequest();
}

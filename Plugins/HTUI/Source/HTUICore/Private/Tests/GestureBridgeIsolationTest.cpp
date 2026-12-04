// Checks that the gesture bridge is the only code in the library that reads Interaction SDK input, by reading
// the library's own source files:
//
// - No feature module (any HTUI module but HTUICore) lists an Interaction SDK module in its build file or
//   includes an SDK header.
// - HTUICore lists the SDK only as a private dependency, so its headers can't reach a module that uses the core.
// - Inside HTUICore, no public header includes an SDK header, and exactly one file does:
//   Private/Sources/HTUIIsdkPointerSource.h.

#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HTUIGestureBridgeIsolation
{
	FString LibrarySourceDir() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectPluginsDir() / TEXT("HTUI/Source")); }

	/** The one file allowed to name SDK input headers. */
	const TCHAR* AllowedSdkIncluder = TEXT("HTUICore/Private/Sources/HTUIIsdkPointerSource.h");

	bool IsSdkModule(const FString& ModuleName)
	{
		return ModuleName.StartsWith(TEXT("OculusInteraction"));
	}

	/** Headers of the installed Interaction SDK, if it is in the project's Plugins folder. */
	TArray<FString> InstalledSdkHeaders()
	{
		TArray<FString> Headers;
		TArray<FString> Plugins;
		IFileManager::Get().FindFilesRecursive(Plugins, *FPaths::ConvertRelativePathToFull(FPaths::ProjectPluginsDir()), TEXT("OculusInteraction*.uplugin"), true, false);
		for (const FString& Plugin : Plugins)
		{
			TArray<FString> Found;
			IFileManager::Get().FindFilesRecursive(Found, *FPaths::GetPath(Plugin), TEXT("*.h"), true, false);
			for (FString& Header : Found)
			{
				FPaths::NormalizeFilename(Header);
				if (!Header.Contains(TEXT("/Intermediate/")))
				{
					Headers.Add(Header);
				}
			}
		}
		return Headers;
	}

	/** Does an include, as written, name an SDK header? The SDK's own type names start with Isdk. */
	bool IsSdkInclude(const FString& Included, const TArray<FString>& SdkHeaders)
	{
		if (FPaths::GetCleanFilename(Included).StartsWith(TEXT("Isdk")) || Included.Contains(TEXT("/Isdk")))
		{
			return true;
		}
		const FString Suffix = TEXT("/") + Included;
		return SdkHeaders.ContainsByPredicate([&Suffix](const FString& Header) { return Header.EndsWith(Suffix); });
	}

	/** The paths between the quotes of the file's #include "..." lines. */
	TArray<FString> ReadIncludes(const FString& File)
	{
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *File);
		TArray<FString> Includes;
		for (const FString& Line : Lines)
		{
			FString AfterQuote;
			FString Included;
			if (Line.TrimStart().StartsWith(TEXT("#include"))
				&& Line.Split(TEXT("\""), nullptr, &AfterQuote)
				&& AfterQuote.Split(TEXT("\""), &Included, nullptr))
			{
				Includes.Add(Included);
			}
		}
		return Includes;
	}

	/** (Is it a private dependency line, module name) for each dependency in a build file. */
	TArray<TPair<bool, FString>> ReadDependencies(const FString& BuildFile)
	{
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *BuildFile);
		TArray<TPair<bool, FString>> Dependencies;
		for (const FString& Line : Lines)
		{
			if (!Line.Contains(TEXT("DependencyModuleNames")) || Line.TrimStart().StartsWith(TEXT("//")))
			{
				continue;
			}
			const bool bPrivate = Line.Contains(TEXT("PrivateDependencyModuleNames"));
			TArray<FString> Parts;
			Line.ParseIntoArray(Parts, TEXT("\""), false);
			for (int32 i = 1; i < Parts.Num(); i += 2)
			{
				Dependencies.Emplace(bPrivate, Parts[i]);
			}
		}
		return Dependencies;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIGestureBridgeIsolationTest, "HTUI.Core.GestureBridge.Isolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHTUIGestureBridgeIsolationTest::RunTest(const FString& Parameters)
{
	using namespace HTUIGestureBridgeIsolation;

	const FString Root = LibrarySourceDir();
	const TArray<FString> SdkHeaders = InstalledSdkHeaders();

	// Build files: only HTUICore names the SDK, and only privately.
	TArray<FString> BuildFiles;
	IFileManager::Get().FindFilesRecursive(BuildFiles, *Root, TEXT("*.Build.cs"), true, false);
	TestTrue(TEXT("Found the library's build files"), BuildFiles.Num() > 1);
	bool bCoreListsSdk = false;
	for (const FString& BuildFile : BuildFiles)
	{
		const bool bIsCore = FPaths::GetCleanFilename(BuildFile) == TEXT("HTUICore.Build.cs");
		for (const TPair<bool, FString>& Dependency : ReadDependencies(BuildFile))
		{
			if (!IsSdkModule(Dependency.Value))
			{
				continue;
			}
			if (bIsCore)
			{
				bCoreListsSdk = true;
				TestTrue(FString::Printf(TEXT("HTUICore lists %s as a private dependency"), *Dependency.Value), Dependency.Key);
			}
			else
			{
				AddError(FString::Printf(TEXT("%s depends on %s. Only HTUICore may read Interaction SDK input."), *FPaths::GetCleanFilename(BuildFile), *Dependency.Value));
			}
		}
	}
	TestTrue(TEXT("HTUICore depends on the Interaction SDK"), bCoreListsSdk);

	// Sources: exactly one file names SDK headers, and it's the core's pointer source.
	TArray<FString> SourceFiles;
	IFileManager::Get().FindFilesRecursive(SourceFiles, *Root, TEXT("*.*"), true, false);
	int32 FilesChecked = 0;
	TArray<FString> SdkIncluders;
	for (FString File : SourceFiles)
	{
		if (!File.EndsWith(TEXT(".h")) && !File.EndsWith(TEXT(".cpp")))
		{
			continue;
		}
		FPaths::NormalizeFilename(File);
		if (File.Contains(TEXT("/Intermediate/")))
		{
			continue;
		}
		++FilesChecked;

		for (const FString& Included : ReadIncludes(File))
		{
			if (IsSdkInclude(Included, SdkHeaders))
			{
				SdkIncluders.AddUnique(File);
				if (!File.EndsWith(AllowedSdkIncluder))
				{
					AddError(FString::Printf(TEXT("%s includes the Interaction SDK header %s. Only %s may."), *File, *Included, AllowedSdkIncluder));
				}
			}
		}
	}
	TestTrue(TEXT("Some source files were checked"), FilesChecked > 0);
	TestEqual(TEXT("Files that include SDK headers"), SdkIncluders.Num(), 1);
	return true;
}

#endif

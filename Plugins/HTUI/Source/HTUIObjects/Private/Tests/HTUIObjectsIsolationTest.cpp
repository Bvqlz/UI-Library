// Checks the "module holds no application types" rule by reading the module's
// own source files. It fails if HTUIObjects.Build.cs lists anything besides the
// engine basics and HTUICore, or if any file in the module includes a header
// that lives in the game's Source folder or in another project plugin.

#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HTUIObjectsIsolation
{
	FString ModuleDir() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectPluginsDir() / TEXT("HTUI/Source/HTUIObjects")); }
	FString CoreDir() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectPluginsDir() / TEXT("HTUI/Source/HTUICore")); }

	/** Every quoted name on the lines that add module dependencies. */
	TArray<FString> ReadDependencies(const FString& BuildFile)
	{
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *BuildFile);

		TArray<FString> Names;
		for (const FString& Line : Lines)
		{
			if (!Line.Contains(TEXT("DependencyModuleNames")))
			{
				continue;
			}
			TArray<FString> Parts;
			Line.ParseIntoArray(Parts, TEXT("\""), false);
			for (int32 i = 1; i < Parts.Num(); i += 2)
			{
				Names.Add(Parts[i]);
			}
		}
		return Names;
	}

	/** Full paths of headers the module must never include: the game's and other plugins'. */
	TArray<FString> ForbiddenHeaders()
	{
		TArray<FString> Found;
		IFileManager::Get().FindFilesRecursive(Found, *FPaths::ConvertRelativePathToFull(FPaths::GameSourceDir()), TEXT("*.h"), true, false);

		TArray<FString> PluginHeaders;
		IFileManager::Get().FindFilesRecursive(PluginHeaders, *FPaths::ConvertRelativePathToFull(FPaths::ProjectPluginsDir()), TEXT("*.h"), true, false);
		for (const FString& Header : PluginHeaders)
		{
			// The library's own modules are allowed (HTUIObjects can include itself and HTUICore).
			// Intermediate holds build output, including our own .generated.h files.
			if (!Header.StartsWith(ModuleDir()) && !Header.StartsWith(CoreDir()) && !Header.Contains(TEXT("/Intermediate/")))
			{
				Found.Add(Header);
			}
		}

		for (FString& Header : Found)
		{
			FPaths::NormalizeFilename(Header);
		}
		return Found;
	}

	/** Does the include as written (e.g. "Foo/Bar.h") point at one of these headers? */
	const FString* FindMatch(const TArray<FString>& Headers, const FString& Included)
	{
		const FString Suffix = TEXT("/") + Included;
		return Headers.FindByPredicate([&Suffix](const FString& Header) { return Header.EndsWith(Suffix); });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIObjectsIsolationTest, "HTUI.Objects.Isolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHTUIObjectsIsolationTest::RunTest(const FString& Parameters)
{
	using namespace HTUIObjectsIsolation;

	// The build file depends only on the core.
	const FString BuildFile = ModuleDir() / TEXT("HTUIObjects.Build.cs");
	if (!TestTrue(TEXT("Found HTUIObjects.Build.cs"), FPaths::FileExists(BuildFile)))
	{
		return false;
	}
	const TSet<FString> Allowed = { TEXT("Core"), TEXT("CoreUObject"), TEXT("Engine"), TEXT("HTUICore") };
	const TArray<FString> Dependencies = ReadDependencies(BuildFile);
	TestTrue(TEXT("Build file lists HTUICore"), Dependencies.Contains(TEXT("HTUICore")));
	for (const FString& Dependency : Dependencies)
	{
		TestTrue(FString::Printf(TEXT("Build file dependency '%s' is allowed"), *Dependency), Allowed.Contains(Dependency));
	}

	// No file in the module includes an application or other-plugin header.
	const TArray<FString> Forbidden = ForbiddenHeaders();
	TArray<FString> SourceFiles;
	IFileManager::Get().FindFilesRecursive(SourceFiles, *ModuleDir(), TEXT("*.*"), true, false);
	int32 FilesChecked = 0;
	for (const FString& File : SourceFiles)
	{
		if (!File.EndsWith(TEXT(".h")) && !File.EndsWith(TEXT(".cpp")))
		{
			continue;
		}
		++FilesChecked;

		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *File);
		for (const FString& Line : Lines)
		{
			// Pull out the path between the quotes of an #include "..." line.
			FString AfterQuote;
			FString Included;
			if (Line.TrimStart().StartsWith(TEXT("#include"))
				&& Line.Split(TEXT("\""), nullptr, &AfterQuote)
				&& AfterQuote.Split(TEXT("\""), &Included, nullptr))
			{
				if (const FString* Match = FindMatch(Forbidden, Included))
				{
					AddError(FString::Printf(TEXT("%s includes %s, which is %s"), *FPaths::GetCleanFilename(File), *Included, **Match));
				}
			}
		}
	}
	TestTrue(TEXT("Some source files were checked"), FilesChecked > 0);
	return true;
}

#endif

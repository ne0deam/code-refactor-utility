#include "RefactorTool.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/FileSystem.h"

using namespace clang;
using namespace clang::ast_matchers;
using namespace clang::tooling;

static llvm::cl::OptionCategory ToolCategory("refactor-tool options");
llvm::cl::opt<std::string> ChangesOutputPath("changes-output",
                                             llvm::cl::desc("Write rewritten file contents to a separate file"),
                                             llvm::cl::value_desc("path"),
                                             llvm::cl::init(""));

int main(int argc, const char **argv) {
    // Парсер опций: Обрабатывает флаги командной строки, компиляционные базы данных.
    auto ExpectedParser = clang::tooling::CommonOptionsParser::create(argc, argv, ToolCategory);
    if (!ExpectedParser) {
        llvm::errs() << ExpectedParser.takeError();
        return 1;
    }
    if (!ChangesOutputPath.empty()) {
        std::error_code EC = llvm::sys::fs::remove(ChangesOutputPath);
        if (EC && EC != std::errc::no_such_file_or_directory) {
            llvm::errs() << "Failed to reset changes output file " << ChangesOutputPath << ": " << EC.message()
                         << "\n";
            return 1;
        }
    }
    CommonOptionsParser &OptionsParser = ExpectedParser.get();
    // Создаем ClangTool
    ClangTool Tool(OptionsParser.getCompilations(), OptionsParser.getSourcePathList());
    // Запускаем RefactorAction.
    return Tool.run(newFrontendActionFactory<CodeRefactorAction>().get());
}
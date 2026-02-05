#include "RefactorTool.h"

#include "clang/Rewrite/Core/Rewriter.h"
#include "clang/Tooling/Tooling.h"

#include <gtest/gtest.h>
#include <string>

#include "llvm/Support/CommandLine.h"

using namespace clang;
using namespace clang::ast_matchers;
using namespace clang::tooling;

// Определяем глобальную опцию, чтобы удовлетворить extern из RefactorTool.h
llvm::cl::opt<std::string> ChangesOutputPath(
    "changes-output",
    llvm::cl::desc("Write rewritten file contents to a separate file"),
    llvm::cl::value_desc("path"),
    llvm::cl::init("")
);

std::string applyRefactorings(const std::string &Code) {
    class TestAction : public clang::ASTFrontendAction {
    public:
        TestAction() = default;

        std::unique_ptr<clang::ASTConsumer> CreateASTConsumer(clang::CompilerInstance &CI,
                                                             llvm::StringRef) override {
            TheRewriter.setSourceMgr(CI.getSourceManager(), CI.getLangOpts());
            return std::make_unique<ComplexConsumer>(TheRewriter);
        }

        void EndSourceFileAction() override {
            const clang::SourceManager &SM = TheRewriter.getSourceMgr();
            const clang::FileID ID = SM.getMainFileID();

            if (const llvm::RewriteBuffer *Buf = TheRewriter.getRewriteBufferFor(ID)) {
                ResultCode.assign(Buf->begin(), Buf->end());
                HasRewrite = true;
            }
        }

        const std::string &getResultCode() const { return ResultCode; }
        bool hasRewrite() const { return HasRewrite; }

    private:
        clang::Rewriter TheRewriter;
        std::string ResultCode;
        bool HasRewrite = false;
    };

    std::vector<std::string> Args = {"-std=c++17", "-fno-delayed-template-parsing"};

    auto Action = std::make_unique<TestAction>();
    TestAction *ActionPtr = Action.get();

    const bool Success =
        clang::tooling::runToolOnCodeWithArgs(std::move(Action), Code, Args, "input.cc");

    if (Success && ActionPtr && ActionPtr->hasRewrite()) {
        return ActionPtr->getResultCode();
    }
    return Code;
}

TEST(VirtualDtorTest, AddsVirtualWhenDerivedExists) {
    constexpr const char *Input = R"cpp(
class Base { ~Base() {} };
class Derived : public Base {};
)cpp";

    constexpr const char *Expected = R"cpp(
class Base { virtual ~Base() {} };
class Derived : public Base {};
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Expected);
}

TEST(VirtualDtorTest, DoesNotAddVirtualToStandaloneClass) {
    constexpr const char *Input = R"cpp(
class A { ~A() {} };
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Input);
}

TEST(OverrideTest, AddsOverrideToOverridingMethod) {
    constexpr const char *Input = R"cpp(
class B { virtual void f(); };
class D : public B { void f() {} };
)cpp";

    constexpr const char *Expected = R"cpp(
class B { virtual void f(); };
class D : public B { void f() override {} };
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Expected);
}

TEST(OverrideTest, DoesNotAddOverrideToNonVirtualMethod) {
    constexpr const char *Input = R"cpp(
class X { void g() {} };
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Input);
}

TEST(OverrideTest, AddsOverrideToPureVirtualMethodImplementation) {
    constexpr const char *Input = R"cpp(
class Base { public:
    virtual void foo() = 0;
};

class Derived : public Base { public:
    void foo() override {}
};
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Input);
}

TEST(OverrideTest, AddsOverrideBeforePureSpecifierInDeclaration) {
    constexpr const char *Input = R"cpp(
class Base { public:
    virtual void foo() = 0;
};

class Derived : public Base { public:
    void foo() = 0;
};
)cpp";

    constexpr const char *Expected = R"cpp(
class Base { public:
    virtual void foo() = 0;
};

class Derived : public Base { public:
    void foo() override = 0;
};
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Expected);
}

TEST(RangeForTest, AddsAmpersandToConstStdString) {
    constexpr const char *Input = R"cpp(
#include <string>
#include <vector>

void foo() {
    std::vector<std::string> v;
    for (const std::string s : v) {}
}
)cpp";

    constexpr const char *Expected = R"cpp(
#include <string>
#include <vector>

void foo() {
    std::vector<std::string> v;
    for (const std::string& s : v) {}
}
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Expected);
}

TEST(RangeForTest, DoesNotAddAmpersandToInt) {
    constexpr const char *Input = R"cpp(
#include <vector>

void foo() {
    std::vector<int> v;
    for (const int x : v) {}
}
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Input);
}

TEST(RefactoringTest, MultipleChangesInOneFile) {
    constexpr const char *Input = R"cpp(
class Base { public:
    ~Base() {}
    virtual void foo() {}
};

class Derived : public Base { public:
    void foo() {}
};

#include <vector>
#include <string>

void test() {
    std::vector<std::string> vec;
    for (const std::string item : vec) {}
}
)cpp";

    constexpr const char *Expected = R"cpp(
class Base { public:
    virtual ~Base() {}
    virtual void foo() {}
};

class Derived : public Base { public:
    void foo() override {}
};

#include <vector>
#include <string>

void test() {
    std::vector<std::string> vec;
    for (const std::string& item : vec) {}
}
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Expected);
}

TEST(RefactoringTest, NoChangesForCorrectCode) {
    constexpr const char *Input = R"cpp(
class GoodBase { public:
    virtual ~GoodBase() {}
    virtual void method() {}
};

class GoodDerived : public GoodBase { public:
    void method() override {}
};

#include <vector>
#include <string>

void test() {
    std::vector<std::string> vec;
    for (const std::string& item : vec) {}
}
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Input);
}

TEST(RefactoringTest, TemplateClassWithDestructor) {
    constexpr const char *Input = R"cpp(
template<typename T>
class Base { public:
    ~Base() {}
};

class Derived : public Base<int> {};
)cpp";

    constexpr const char *Expected = R"cpp(
template<typename T>
class Base { public:
    virtual ~Base() {}
};

class Derived : public Base<int> {};
)cpp";

    EXPECT_EQ(applyRefactorings(Input), Expected);
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    const int result = RUN_ALL_TESTS();

    // Используем _exit вместо exit/return, чтобы избежать проблем при finalization
    // глобальных объектов LLVM/Clang (например, "pure virtual method called",
    // "free(): invalid pointer"), которые возникают из-за некорректного
    // static objects destruction order в shared-библиотеках Clang/LLVM.
    // Для unit tests это безопасно: все результаты уже получены,
    // а graceful shutdown не требуется.
    _exit(result);
}
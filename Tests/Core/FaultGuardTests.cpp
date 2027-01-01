#include "Core/FaultGuard.h"
#include "Level/GameErrorTestTypes.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using Core::FaultKind;
using Tests::FailureKind;

namespace
{
#if defined(__aarch64__)
    constexpr bool DividingByZeroFaults = false;
#else
    constexpr bool DividingByZeroFaults = true;
#endif

    struct FaultCase
    {
        FailureKind failure;
        FaultKind expected;
    };

    class FaultGuardTests : public ::testing::TestWithParam<FaultCase>
    {
    };

    void FailInNoexcept() noexcept
    {
        Tests::Fail(FailureKind::StandardException);
    }

    void FillStack()
    {
        volatile unsigned char bytes[16 * 1024];
        for (volatile unsigned char& byte : bytes)
        {
            byte = 0xFF;
        }
    }

    void (*volatile s_fillStack)() = FillStack;
}

TEST_P(FaultGuardTests, ContainsTheFaultEveryTime)
{
    if (GetParam().failure == FailureKind::DivisionByZero && !DividingByZeroFaults)
    {
        GTEST_SKIP() << "This processor does not fault when an integer is divided by zero";
    }
    for (int repeat = 0; repeat < 3; ++repeat)
    {
        std::optional<Core::Fault> fault = Core::FaultGuard::Run([] { Tests::Fail(GetParam().failure); });
        ASSERT_TRUE(fault);
        EXPECT_EQ(static_cast<int>(fault->kind), static_cast<int>(GetParam().expected)) << Core::DescribeFault(*fault);
        EXPECT_FALSE(Core::DescribeFault(*fault).empty());
        EXPECT_FALSE(Core::FaultGuard::IsActive());
    }
}

INSTANTIATE_TEST_SUITE_P(EveryKind, FaultGuardTests, ::testing::Values(
    FaultCase{ FailureKind::StandardException, FaultKind::Exception },
    FaultCase{ FailureKind::UnknownException, FaultKind::Exception },
    FaultCase{ FailureKind::NullPointer, FaultKind::MemoryAccess },
    FaultCase{ FailureKind::Assertion, FaultKind::Assertion },
    FaultCase{ FailureKind::StackOverflow, FaultKind::StackOverflow },
    FaultCase{ FailureKind::DivisionByZero, FaultKind::Arithmetic },
    FaultCase{ FailureKind::PureVirtualCall, FaultKind::PureVirtualCall },
    FaultCase{ FailureKind::Terminate, FaultKind::Terminate },
    FaultCase{ FailureKind::Abort, FaultKind::Abort }));

TEST(FaultGuardScopeTests, ExceptionLeavingNoexceptFunctionIsContained)
{
    std::optional<Core::Fault> fault = Core::FaultGuard::Run([] { FailInNoexcept(); });
    ASSERT_TRUE(fault);
    EXPECT_EQ(fault->kind, FaultKind::Terminate);
}

TEST(FaultGuardScopeTests, NestedGuardsStopAtTheInnermost)
{
    bool continued = false;
    std::optional<Core::Fault> outer = Core::FaultGuard::Run([&]
    {
        std::optional<Core::Fault> inner = Core::FaultGuard::Run([] { Tests::Fail(FailureKind::NullPointer); });
        EXPECT_TRUE(inner);
        EXPECT_TRUE(Core::FaultGuard::IsActive());
        continued = true;
    });
    EXPECT_FALSE(outer);
    EXPECT_TRUE(continued);
}

TEST(FaultGuardScopeTests, StackOverflowIsContainedWhateverTheStackHeldBefore)
{
    for (int repeat = 0; repeat < 3; ++repeat)
    {
        s_fillStack();
        std::optional<Core::Fault> fault = Core::FaultGuard::Run([] { Tests::Fail(FailureKind::StackOverflow); });
        ASSERT_TRUE(fault);
        EXPECT_EQ(fault->kind, FaultKind::StackOverflow);
    }
}

TEST(FaultGuardScopeTests, SuccessfulStepReportsNothing)
{
    int runs = 0;
    EXPECT_FALSE(Core::FaultGuard::Run([&] { ++runs; }));
    EXPECT_EQ(runs, 1);
}

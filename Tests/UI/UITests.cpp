#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Core/EngineLayout.h"
#include "Core/FileSystem.h"
#include "Framework/Camera.h"
#include "Level/Level.h"
#include "Reflection/TypeRegistry.h"
#include "Rendering/TextureCapture.h"
#include "Runtime/RenderContext.h"
#include "UI/CameraScreen.h"
#include "UI/CssValues.h"
#include "UI/Document.h"
#include "UI/Font.h"
#include "UI/ScreenRenderer.h"
#include "UI/UITestTypes.h"

#include <gtest/gtest.h>

#include <array>
#include <filesystem>
#include <limits>

using namespace DeimosForge;
using namespace DeimosForge::UI;

namespace
{
    const char* HudMarkup = R"(<Screen>
    <Style>
        .hud { padding: 24px; gap: 10px; flex-direction: column; align-items: flex-start; }
        .card { background-color: #202428cc; border-radius: 8px; padding: 12px; gap: 8px; width: 320px; border: 2px #4a8be0; }
        .title { font-size: 28px; color: #ffd166; }
        #leave { background-color: #8a2b2b; }
        Label.small { font-size: 14px; color: #c0c0c0; }
    </Style>
    <Panel class="hud">
        <Panel class="card">
            <Label class="title" text="Hello {Player.m_playerName}" />
            <Label name="health" text="Health {Player.m_health} / {Player.m_maxHealth:0}" />
            <ProgressBar name="bar" value="{Player.m_health}" max="{Player.m_maxHealth}" style="width: 100%;" />
            <Label class="small" text="Volume" />
            <Slider name="volume" value="{Player.m_volume}" min="0" max="1" style="width: 100%;" />
            <Button name="leave" text="Leave Game" onClick="{Player.m_leaveRequested}" />
            <Label name="bad" text="{Player.m_notUI}" />
        </Panel>
    </Panel>
</Screen>)";
}

TEST(UITests, StyleSheetParsesSelectorsAndSpecificity)
{
    StyleSheet sheet;
    ASSERT_TRUE(sheet.Parse("Button, .primary:hover { color: #ff0000; } /* c */ .a .b { width: 50%; }"));
    ASSERT_EQ(sheet.GetRules().size(), 2u);
    EXPECT_EQ(sheet.GetRules()[0].selectors.size(), 2u);
    EXPECT_EQ(sheet.GetRules()[0].selectors[1].specificity, 20);
    EXPECT_EQ(sheet.GetRules()[1].selectors[0].parts.size(), 2u);
    Math::Color color;
    ASSERT_TRUE(ParseColor("#4a8be0cc", color));
    EXPECT_NEAR(color.a, 0.8f, 0.01f);
    EXPECT_EQ(ParseLength("50%")->unit, LengthUnit::Percent);
}

TEST(UITests, BindingsLayoutInputAndRendering)
{
    Level::Level level;
    auto* player = static_cast<Tests::UITestPlayer*>(*level.CreateObject(Tests::UITestPlayer::StaticType()));
    Document document;
    Core::Result<void> loaded = document.LoadFromText(HudMarkup);
    ASSERT_TRUE(loaded) << loaded.GetError().GetText();
    BindingRoots roots;
    roots.level = &level;
    roots.Set(BindingRoot::Player, player);

    UIInput input;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    Element* health = document.Find("health");
    ASSERT_NE(health, nullptr);
    EXPECT_EQ(health->GetText(), "Health 75 / 100");
    EXPECT_FLOAT_EQ(document.Find("bar")->GetValue(), 75.0f);
    EXPECT_FLOAT_EQ(document.Find("bar")->GetMaximum(), 100.0f);
    EXPECT_EQ(document.Find("bad")->GetText(), "");
    EXPECT_GT(health->GetWidth(), 50.0f);
    EXPECT_NEAR(document.Find("leave")->GetY() > health->GetY() ? 1.0f : 0.0f, 1.0f, 0.0f);

    player->m_health = 30;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    EXPECT_EQ(health->GetText(), "Health 30 / 100");

    Element* leave = document.Find("leave");
    float cx = leave->GetX() + leave->GetWidth() * 0.5f;
    float cy = leave->GetY() + leave->GetHeight() * 0.5f;
    input.mouse = { cx, cy };
    input.mousePressed = true;
    input.mouseDown = true;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    EXPECT_TRUE(leave->IsPressed());
    input.mousePressed = false;
    input.mouseDown = false;
    input.mouseReleased = true;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    EXPECT_TRUE(player->m_leaveRequested);

    Element* slider = document.Find("volume");
    input = UIInput();
    input.mouse = { slider->GetX() + slider->GetWidth() * 0.75f, slider->GetY() + slider->GetHeight() * 0.5f };
    input.mousePressed = true;
    input.mouseDown = true;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    input.mousePressed = false;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    EXPECT_NEAR(player->m_volume, 0.75f, 0.02f);
    input.mouseDown = false;
    input.mouseReleased = true;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);

    input.mouse.x = slider->GetX() + slider->GetWidth() * 0.25f;
    input.mousePressed = true;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    EXPECT_NEAR(player->m_volume, 0.25f, 0.02f);
    EXPECT_FALSE(slider->IsPressed());

    player->m_leaveRequested = false;
    input.mouse = { cx, cy };
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    EXPECT_TRUE(player->m_leaveRequested);
    input.mouseDown = true;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    EXPECT_TRUE(leave->IsPressed());
    player->m_leaveRequested = false;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    EXPECT_TRUE(player->m_leaveRequested);
    EXPECT_TRUE(leave->IsPressed());
    input.mouseDown = false;
    input.mousePressed = false;
    document.Update(roots, input, 640.0f, 360.0f, 0.016f);
    EXPECT_FALSE(leave->IsPressed());

    std::unique_ptr<Runtime::RenderContext> renderContext = Tests::CreateTestRenderContext();
    ASSERT_NE(renderContext, nullptr);
    RHI::Device& device = renderContext->GetDevice();
    RHI::TextureDesc desc;
    desc.width = 640;
    desc.height = 360;
    desc.format = RHI::Format::RGBA8Unorm;
    desc.usage = RHI::TextureUsageRenderTarget | RHI::TextureUsageSampled;
    auto target = device.CreateTexture(desc);
    RHI::CommandList& commands = device.BeginFrame();
    RHI::RenderPassDesc clear;
    clear.colors.push_back({ target.get(), 0, 0, RHI::LoadAction::Clear, { 0.18f, 0.32f, 0.45f, 1.0f } });
    commands.BeginRenderPass(clear);
    commands.EndRenderPass();
    ScreenRenderer::Get().RenderDocument(commands, document, target.get(), 1.0f);
    device.EndFrame({});
    std::vector<uint8_t> pixels;
    ASSERT_TRUE(Rendering::ReadbackRGBA(device, *target, pixels));
    Rendering::SavePng(device, *target, Tests::TestOutputPath("DeimosForge_UITest.png"));
    size_t index = (static_cast<size_t>(cy) * 640 + static_cast<size_t>(cx - leave->GetWidth() * 0.45f)) * 4;
    EXPECT_GT(pixels[index], pixels[index + 2]);
}

TEST(UITests, ReloadingGameCodeKeepsTypedTextAndFocus)
{
    std::filesystem::path root = Tests::MakeTempDirectory("ReloadUI");
    std::filesystem::create_directories(root / "Assets");
    ASSERT_TRUE(Core::FileSystem::WriteText(root / "Assets" / "Menu.screen.xml", R"(<Screen><Panel><TextField name="field" /><Toggle name="toggle" /><Slider name="slider" /></Panel></Screen>)"));
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    ASSERT_TRUE(database.Open(root));
    Core::Guid screen = database.FindRecordByPath("Menu.screen.xml")->guid;
    std::unique_ptr<Runtime::RenderContext> context = Tests::CreateTestRenderContext();
    ASSERT_NE(context, nullptr);
    RHI::TextureDesc desc;
    desc.width = 64;
    desc.height = 64;
    desc.format = RHI::Format::BGRA8Unorm;
    desc.usage = RHI::TextureUsageRenderTarget;
    std::unique_ptr<RHI::Texture> target = context->GetDevice().CreateTexture(desc);
    Core::Guid view = Core::Guid::Generate();
    ScreenRenderer& renderer = ScreenRenderer::Get();
    auto render = [&]
    {
        renderer.RenderScreen(context->GetDevice().BeginFrame(), view, screen, BindingRoots(), target.get(), nullptr);
        context->GetDevice().EndFrame({});
    };
    render();
    Document* document = renderer.GetDocument(view);
    ASSERT_NE(document, nullptr);
    Element* field = document->Find("field");
    UIInput input;
    input.mouse = { field->GetX() + 1.0f, field->GetY() + 1.0f };
    input.mousePressed = input.mouseDown = true;
    input.text = U"Ada";
    document->Update(BindingRoots(), input, 64.0f, 64.0f, 0.0f);
    document->Find("toggle")->SetBool(true);
    document->Find("slider")->SetValue(0.75f);
    ASSERT_TRUE(document->HasFocus());

    Reflection::TypeRegistry::OnModuleUnloading().Broadcast("Game");
    EXPECT_EQ(renderer.GetDocument(view), nullptr);
    render();
    document = renderer.GetDocument(view);
    ASSERT_NE(document, nullptr);
    EXPECT_EQ(document->Find("field")->GetText(), "Ada");
    EXPECT_TRUE(document->Find("field")->IsFocused());
    EXPECT_TRUE(document->HasFocus());
    EXPECT_TRUE(document->Find("toggle")->GetBool());
    EXPECT_FLOAT_EQ(document->Find("slider")->GetValue(), 0.75f);
    context.reset();
    database.Close();
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
}

TEST(UITests, CamerasShowTheScreenOfTheirEnabledComponent)
{
    std::filesystem::path root = Tests::MakeTempDirectory("CameraScreen");
    std::filesystem::create_directories(root / "Assets");
    ASSERT_TRUE(Core::FileSystem::WriteText(root / "Assets" / "Hud.screen.xml", "<Screen><Panel /></Screen>"));
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    ASSERT_TRUE(database.Open(root));
    std::unique_ptr<Runtime::RenderContext> context = Tests::CreateTestRenderContext();
    ASSERT_NE(context, nullptr);
    RHI::TextureDesc desc;
    desc.width = 64;
    desc.height = 64;
    desc.format = RHI::Format::BGRA8Unorm;
    desc.usage = RHI::TextureUsageRenderTarget;
    std::unique_ptr<RHI::Texture> target = context->GetDevice().CreateTexture(desc);
    Level::Level level;
    Framework::Camera* camera = *level.CreateObject<Framework::Camera>();
    auto isScreenShown = [&]
    {
        context->DrawOverlays(context->GetDevice().BeginFrame(), *camera, level, *target, nullptr);
        context->GetDevice().EndFrame({});
        return ScreenRenderer::Get().GetDocument(camera->GetId()) != nullptr;
    };
    EXPECT_FALSE(isScreenShown());
    CameraScreen* component = *camera->AddComponent<CameraScreen>();
    component->SetScreen(Assets::AssetReference<ScreenAsset>(database.FindRecordByPath("Hud.screen.xml")->guid));
    EXPECT_TRUE(isScreenShown());
    component->SetEnabled(false);
    EXPECT_FALSE(isScreenShown());
    component->SetEnabled(true);
    EXPECT_TRUE(isScreenShown());
    context->OnLevelClosed();
    EXPECT_EQ(ScreenRenderer::Get().GetDocument(camera->GetId()), nullptr);
    EXPECT_TRUE(isScreenShown());
    Core::Guid destroyed = camera->GetId();
    level.DestroyObjectImmediate(camera);
    camera = *level.CreateObject<Framework::Camera>();
    EXPECT_FALSE(isScreenShown());
    EXPECT_EQ(ScreenRenderer::Get().GetDocument(destroyed), nullptr);
    context.reset();
    database.Close();
}

TEST(UITests, FontTexturesAreFreedWithTheirDevice)
{
    Font* font = FontLibrary::Get().GetDefault();
    ASSERT_NE(font, nullptr);
    for (int run = 0; run < 2; ++run)
    {
        std::unique_ptr<Runtime::RenderContext> context = Tests::CreateTestRenderContext();
        ASSERT_NE(context, nullptr);
        EXPECT_FALSE(font->HasTexture());
        EXPECT_NE(font->GetTexture(context->GetDevice()), nullptr);
    }
    EXPECT_FALSE(font->HasTexture());
}

TEST(UITests, ElementsThatShowTextAcceptChildrenAfterLayout)
{
    Document document;
    ASSERT_TRUE(Tests::Succeeded(document.LoadFromText(R"(<Screen><Style>.icon { width: 40px; height: 40px; }</Style><Button name="button" text="Play" /></Screen>)")));
    document.Update(BindingRoots(), UIInput(), 640.0f, 360.0f, 0.016f);
    auto icon = std::make_unique<Element>(ElementType::Panel, "Panel");
    icon->AddClass("icon");
    Element* added = document.Find("button")->AddChild(std::move(icon));
    document.Update(BindingRoots(), UIInput(), 640.0f, 360.0f, 0.016f);
    EXPECT_FLOAT_EQ(added->GetWidth(), 40.0f);
    EXPECT_GE(document.Find("button")->GetHeight(), 40.0f);
}

TEST(UITests, WrittenNumbersKeepTheirPrecisionAndStayInRange)
{
    Level::Level level;
    auto* player = static_cast<Tests::UITestPlayer*>(*level.CreateObject(Tests::UITestPlayer::StaticType()));
    BindingRoots roots;
    roots.Set(BindingRoot::Player, player);
    auto bound = [&](const char* path) { return *ResolveBinding(path, roots, BindingAccess::Write); };

    EXPECT_TRUE(bound("Player.m_score").WriteString("16777217"));
    EXPECT_EQ(player->m_score, 16777217);
    EXPECT_TRUE(bound("Player.m_score").Trigger());
    EXPECT_EQ(player->m_score, 16777218);
    EXPECT_TRUE(bound("Player.m_score").WriteString("99999999999"));
    EXPECT_EQ(player->m_score, std::numeric_limits<int32_t>::max());
    EXPECT_TRUE(bound("Player.m_score").WriteString("-2.6"));
    EXPECT_EQ(player->m_score, -3);
    EXPECT_TRUE(bound("Player.m_coins").WriteString("4294967295"));
    EXPECT_EQ(player->m_coins, 4294967295u);
    EXPECT_TRUE(bound("Player.m_coins").WriteString("-5"));
    EXPECT_EQ(player->m_coins, 0u);
    EXPECT_TRUE(bound("Player.m_accountId").WriteString("9007199254740993"));
    EXPECT_EQ(player->m_accountId, 9007199254740993);
    EXPECT_TRUE(bound("Player.m_distance").WriteString("123456789.125"));
    EXPECT_EQ(player->m_distance, 123456789.125);
    EXPECT_EQ(bound("Player.m_distance").FormatForEditing(-1), "123456789.125");
    player->m_volume = 0.1f;
    EXPECT_EQ(bound("Player.m_volume").FormatForEditing(-1), "0.1");
}

TEST(UITests, ControllersAreDestroyedOnlyAfterTheyWereCreated)
{
    using Tests::CountingController;
    CountingController::s_created = CountingController::s_destroyed = 0;
    std::string nested;
    for (int depth = 0; depth < 2000; ++depth)
    {
        nested = "<Panel>" + nested + "</Panel>";
    }
    {
        Document document;
        EXPECT_FALSE(document.LoadFromText("<Screen controller=\"CountingController\">" + nested + "</Screen>"));
    }
    EXPECT_EQ(CountingController::s_destroyed, 0);
    {
        Document document;
        ASSERT_TRUE(Tests::Succeeded(document.LoadFromText("<Screen controller=\"CountingController\"><Panel /></Screen>")));
    }
    EXPECT_EQ(CountingController::s_destroyed, 0);
    {
        Document document;
        ASSERT_TRUE(Tests::Succeeded(document.LoadFromText("<Screen controller=\"CountingController\"><Panel /></Screen>")));
        document.Update(BindingRoots(), UIInput(), 640.0f, 360.0f, 0.016f);
    }
    EXPECT_EQ(CountingController::s_created, 1);
    EXPECT_EQ(CountingController::s_destroyed, 1);
}

TEST(UITests, APressWhoseReleaseIsNeverSeenIsNoClick)
{
    Level::Level level;
    auto* player = static_cast<Tests::UITestPlayer*>(*level.CreateObject(Tests::UITestPlayer::StaticType()));
    Document document;
    ASSERT_TRUE(Tests::Succeeded(document.LoadFromText(R"(<Screen><Button name="coin" text="Coin" onClick="{Player.m_score}" /></Screen>)")));
    BindingRoots roots;
    roots.level = &level;
    roots.Set(BindingRoot::Player, player);
    UIInput idle;
    document.Update(roots, idle, 640.0f, 360.0f, 0.016f);
    Element* coin = document.Find("coin");
    idle.mouse = { coin->GetX() + 1.0f, coin->GetY() + 1.0f };
    UIInput press = idle;
    press.mousePressed = press.mouseDown = true;
    UIInput release = idle;
    release.mouseReleased = true;

    document.Update(roots, press, 640.0f, 360.0f, 0.016f);
    EXPECT_TRUE(coin->IsPressed());
    document.Update(roots, idle, 640.0f, 360.0f, 0.016f);
    EXPECT_FALSE(coin->IsPressed());
    document.Update(roots, press, 640.0f, 360.0f, 0.016f);
    EXPECT_EQ(player->m_score, 0);
    document.Update(roots, release, 640.0f, 360.0f, 0.016f);
    EXPECT_EQ(player->m_score, 1);
}

TEST(UITests, HidingAFocusedFieldReleasesTheKeyboard)
{
    Document document;
    ASSERT_TRUE(Tests::Succeeded(document.LoadFromText(R"(<Screen><Panel name="menu"><TextField name="field" /></Panel></Screen>)")));
    document.Update(BindingRoots(), UIInput(), 640.0f, 360.0f, 0.016f);
    Element* field = document.Find("field");
    UIInput input;
    input.mouse = { field->GetX() + 1.0f, field->GetY() + 1.0f };
    input.mousePressed = input.mouseDown = true;
    input.text = U"Ada";
    document.Update(BindingRoots(), input, 640.0f, 360.0f, 0.016f);
    ASSERT_TRUE(document.HasFocus());

    document.Find("menu")->SetMarkupHidden(true);
    UIInput typing;
    typing.text = U"wasd";
    document.Update(BindingRoots(), typing, 640.0f, 360.0f, 0.016f);
    EXPECT_FALSE(document.HasFocus());
    EXPECT_FALSE(field->IsFocused());
    EXPECT_EQ(field->GetText(), "Ada");
}

TEST(UITests, SlidersFollowABoundMaximum)
{
    Level::Level level;
    auto* player = static_cast<Tests::UITestPlayer*>(*level.CreateObject(Tests::UITestPlayer::StaticType()));
    Document document;
    ASSERT_TRUE(Tests::Succeeded(document.LoadFromText(R"(<Screen><Slider name="slider" value="{Player.m_volume}" max="{Player.m_maxHealth}" /></Screen>)")));
    BindingRoots roots;
    roots.level = &level;
    roots.Set(BindingRoot::Player, player);
    document.Update(roots, UIInput(), 640.0f, 360.0f, 0.016f);
    EXPECT_FLOAT_EQ(document.Find("slider")->GetMaximum(), 100.0f);
}

TEST(UITests, FontsFollowTheirAssets)
{
    std::filesystem::path root = Tests::MakeTempDirectory("Fonts");
    std::filesystem::path file = root / "Assets" / "Title.ttf";
    std::filesystem::create_directories(file.parent_path());
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    ASSERT_TRUE(database.Open(root));
    FontLibrary& fonts = FontLibrary::Get();
    EXPECT_EQ(fonts.Get("Title.ttf"), fonts.GetDefault());

    std::filesystem::copy_file(Core::FileSystem::PackageContentDirectory("UI") / Core::EngineLayout::FontsFolder / Core::EngineLayout::DefaultFontFileName, file);
    database.Refresh();
    Font* added = fonts.Get("Title.ttf");
    EXPECT_NE(added, fonts.GetDefault());
    database.Refresh();
    EXPECT_EQ(fonts.Get("Title.ttf"), added);

    std::filesystem::remove(file);
    database.Refresh();
    EXPECT_EQ(fonts.Get("Title.ttf"), fonts.GetDefault());
    database.Close();
}

TEST(UITests, LaterRulesWinOverEarlierOnesAfterDroppedRules)
{
    Document document;
    ASSERT_TRUE(Tests::Succeeded(document.LoadFromText(R"(<Screen>
        <Style>Panel:unknown { width: 10px; } Panel:unknown { width: 20px; } .box { width: 50px; }</Style>
        <Style>.box { width: 80px; }</Style>
        <Panel name="box" class="box" />
    </Screen>)")));
    document.Update(BindingRoots(), UIInput(), 640.0f, 360.0f, 0.016f);
    EXPECT_FLOAT_EQ(document.Find("box")->GetWidth(), 80.0f);
}

TEST(UITests, EdgesAreSharpOnRetinaDisplays)
{
    constexpr uint32_t Size = 100;
    Document document;
    ASSERT_TRUE(Tests::Succeeded(document.LoadFromText(R"(<Screen><Panel style="margin: 10px; width: 30px; height: 30px; background-color: #ffffff; border: 2px #ff0000;" /></Screen>)")));
    document.Update(BindingRoots(), UIInput(), 50.0f, 50.0f, 0.016f);
    std::unique_ptr<Runtime::RenderContext> context = Tests::CreateTestRenderContext();
    ASSERT_NE(context, nullptr);
    RHI::Device& device = context->GetDevice();
    RHI::TextureDesc desc;
    desc.width = Size;
    desc.height = Size;
    desc.format = RHI::Format::RGBA8Unorm;
    desc.usage = RHI::TextureUsageRenderTarget | RHI::TextureUsageSampled;
    std::unique_ptr<RHI::Texture> target = device.CreateTexture(desc);
    RHI::CommandList& commands = device.BeginFrame();
    RHI::RenderPassDesc clear;
    clear.colors.push_back({ target.get(), 0, 0, RHI::LoadAction::Clear, { 0.0f, 0.0f, 0.0f, 1.0f } });
    commands.BeginRenderPass(clear);
    commands.EndRenderPass();
    ScreenRenderer::Get().RenderDocument(commands, document, target.get(), 2.0f);
    device.EndFrame({});
    std::vector<uint8_t> pixels;
    ASSERT_TRUE(Rendering::ReadbackRGBA(device, *target, pixels));
    auto pixel = [&](size_t x)
    {
        size_t index = (Size / 2 * Size + x) * 4;
        return std::array<int, 3>{ pixels[index], pixels[index + 1], pixels[index + 2] };
    };
    const std::array<int, 3> black{ 0, 0, 0 };
    const std::array<int, 3> red{ 255, 0, 0 };
    const std::array<int, 3> white{ 255, 255, 255 };
    EXPECT_EQ(pixel(19), black);
    EXPECT_EQ(pixel(20), red);
    EXPECT_EQ(pixel(23), red);
    EXPECT_EQ(pixel(24), white);
}

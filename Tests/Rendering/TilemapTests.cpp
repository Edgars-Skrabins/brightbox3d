#include "Common/TestUtilities.h"
#include "Level/Level.h"
#include "Rendering/TileBoxes.h"
#include "Rendering/Tilemap.h"
#include "Serialization/ObjectSerializer.h"
#include "TileBrush.h"

#include <gtest/gtest.h>

using namespace BrightBox3D;
using namespace BrightBox3D::Rendering;
namespace TileBrush = BrightBox3D::Editor::TileBrush;

namespace
{
    bool IsTile(int32_t tile)
    {
        return tile != EmptyTile;
    }

    class TilemapTests : public ::testing::Test
    {
    protected:
        Level::Level m_level;
        Tilemap& m_tilemap = **(*m_level.CreateObject(Level::LevelObject::StaticType()))->AddComponent<Tilemap>();
    };
}

TEST(TileChunkTests, EncodesAndDecodes)
{
    TileChunk chunk;
    chunk.tiles[0] = 7;
    chunk.tiles[1] = 7;
    chunk.tiles[40] = 123;
    TileChunk decoded;
    std::optional<TilePosition> position = TileChunk::Decode(chunk.Encode({ -3, 12 }), decoded);
    ASSERT_TRUE(position);
    EXPECT_EQ(*position, (TilePosition{ -3, 12 }));
    EXPECT_EQ(decoded.tiles, chunk.tiles);
}

TEST(TileChunkTests, RejectsDamagedText)
{
    for (const char* text : { "", "0,0", "0,0:", "0,0:1", "0,0:1*1025", "0,0:1*-4", "0,0:-2*1024", "a,0:1*1024", "0,0:1*1024 1", "0,0:1*1024x", "0,0:99999999999*1024" })
    {
        TileChunk chunk;
        EXPECT_FALSE(TileChunk::Decode(text, chunk)) << text;
    }
}

TEST(TileChunkTests, NegativeTilesFallInNegativeChunks)
{
    EXPECT_EQ(TileChunk::PositionOf({ -1, -32 }), (TilePosition{ -1, -1 }));
    EXPECT_EQ(TileChunk::PositionOf({ -33, 32 }), (TilePosition{ -2, 1 }));
    EXPECT_EQ(TileChunk::IndexOf({ -1, 0 }), 31u);
}

TEST_F(TilemapTests, SetsErasesAndDropsEmptyChunks)
{
    m_tilemap.SetTile({ -5, 40 }, 3);
    EXPECT_EQ(m_tilemap.GetTile({ -5, 40 }), 3);
    EXPECT_EQ(m_tilemap.GetTile({ 0, 0 }), EmptyTile);
    EXPECT_EQ(m_tilemap.GetChunks().size(), 1u);
    m_tilemap.SetTile({ -5, 40 }, EmptyTile);
    EXPECT_TRUE(m_tilemap.GetChunks().empty());
}

TEST_F(TilemapTests, SurvivesSavingAndLoading)
{
    m_tilemap.SetTile({ 0, 0 }, 1);
    m_tilemap.SetTile({ 100, -100 }, 2);
    Serialization::JsonDocument document;
    Serialization::SerializeProperties(m_tilemap, document, document.GetAllocator());
    Tilemap& copy = **(*m_level.CreateObject(Level::LevelObject::StaticType()))->AddComponent<Tilemap>();
    Serialization::DeserializeProperties(copy, document);
    copy.OnPropertiesChanged();
    EXPECT_EQ(copy.GetTile({ 0, 0 }), 1);
    EXPECT_EQ(copy.GetTile({ 100, -100 }), 2);
}

TEST_F(TilemapTests, KeepsChunksItCannotRead)
{
    const Reflection::PropertyInfo* property = Tilemap::StaticType().FindProperty("m_chunks");
    ASSERT_NE(property, nullptr);
    auto& saved = property->GetValue<std::vector<std::string>>(&m_tilemap);
    saved = { "broken" };
    m_tilemap.OnPropertiesChanged();
    m_tilemap.SetTile({ 1, 1 }, 5);
    ASSERT_EQ(saved.size(), 2u);
    EXPECT_EQ(saved.back(), "broken");
    EXPECT_EQ(m_tilemap.GetTile({ 1, 1 }), 5);
}

TEST_F(TilemapTests, OnlyChangedChunksGetANewRevision)
{
    m_tilemap.SetTile({ 0, 0 }, 1);
    m_tilemap.SetTile({ 40, 0 }, 1);
    uint64_t first = m_tilemap.GetChunks().at({ 0, 0 }).revision;
    uint64_t second = m_tilemap.GetChunks().at({ 1, 0 }).revision;
    m_tilemap.SetTile({ 41, 0 }, 1);
    EXPECT_EQ(m_tilemap.GetChunks().at({ 0, 0 }).revision, first);
    EXPECT_NE(m_tilemap.GetChunks().at({ 1, 0 }).revision, second);
    m_tilemap.OnPropertiesChanged();
    EXPECT_EQ(m_tilemap.GetChunks().at({ 0, 0 }).revision, first);
}

TEST_F(TilemapTests, MergesTilesIntoFewBoxesAcrossChunks)
{
    TileBrush::Apply(m_tilemap, TileBrush::Rectangle({ -40, -2 }, { 40, 1 }), 1);
    m_tilemap.SetTile({ 0, 5 }, 1);
    std::vector<TileRectangle> rectangles = MergeTiles(m_tilemap.GetChunks(), IsTile);
    ASSERT_EQ(rectangles.size(), 2u);
    EXPECT_EQ(rectangles[0].minimum, (TilePosition{ -40, -2 }));
    EXPECT_EQ(rectangles[0].maximum, (TilePosition{ 41, 2 }));
    EXPECT_EQ(rectangles[1].minimum, (TilePosition{ 0, 5 }));
}

TEST_F(TilemapTests, FillStaysInsideWalls)
{
    TileBrush::Apply(m_tilemap, TileBrush::Rectangle({ 0, 0 }, { 6, 6 }), 1);
    TileBrush::Apply(m_tilemap, TileBrush::Rectangle({ 1, 1 }, { 5, 5 }), EmptyTile);
    EXPECT_EQ(TileBrush::Fill(m_tilemap, { 3, 3 }).size(), 25u);
    EXPECT_EQ(TileBrush::Fill(m_tilemap, { 0, 0 }).size(), 24u);
    EXPECT_EQ(TileBrush::Fill(m_tilemap, { 20, 20 }).size(), 1024u - 49u);
}

TEST_F(TilemapTests, AreasTooLargeToPaintAreRefused)
{
    m_tilemap.SetTile({ -100000, -100000 }, 1);
    m_tilemap.SetTile({ 100000, 100000 }, 1);
    EXPECT_TRUE(TileBrush::Fill(m_tilemap, { 0, 0 }).empty());
    EXPECT_TRUE(TileBrush::Rectangle({ -100000, -100000 }, { 100000, 100000 }).empty());
}

TEST_F(TilemapTests, HoldsAMillionTiles)
{
    constexpr int32_t Side = 1000;
    TileBrush::Apply(m_tilemap, TileBrush::Rectangle({ 0, 0 }, { Side - 1, Side - 1 }), 1);
    m_tilemap.SetTile({ 500, 500 }, 2);
    Serialization::JsonDocument document;
    Serialization::SerializeProperties(m_tilemap, document, document.GetAllocator());
    Tilemap& copy = **(*m_level.CreateObject(Level::LevelObject::StaticType()))->AddComponent<Tilemap>();
    Serialization::DeserializeProperties(copy, document);
    copy.OnPropertiesChanged();
    EXPECT_EQ(copy.GetTile({ Side - 1, Side - 1 }), 1);
    EXPECT_EQ(copy.GetTile({ 500, 500 }), 2);
    EXPECT_EQ(copy.GetTile({ Side, 0 }), EmptyTile);
    EXPECT_EQ(copy.GetChunks().size(), m_tilemap.GetChunks().size());
    EXPECT_EQ(MergeTiles(copy.GetChunks(), IsTile).size(), 1u);
}

TEST(TileBrushTests, LinesHaveNoGaps)
{
    std::vector<TilePosition> tiles = TileBrush::Line({ -3, 2 }, { 9, -4 });
    EXPECT_EQ(tiles.front(), (TilePosition{ -3, 2 }));
    EXPECT_EQ(tiles.back(), (TilePosition{ 9, -4 }));
    for (size_t index = 1; index < tiles.size(); ++index)
    {
        EXPECT_LE(std::abs(tiles[index].x - tiles[index - 1].x), 1);
        EXPECT_LE(std::abs(tiles[index].y - tiles[index - 1].y), 1);
    }
}

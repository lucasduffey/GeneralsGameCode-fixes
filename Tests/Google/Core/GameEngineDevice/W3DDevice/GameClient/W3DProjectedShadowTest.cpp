/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "../../../Libraries/WWVegas/WW3D2/RendererTestFixture.h"

#include "Common/GlobalData.h"
#include "Common/MapObject.h"
#include "Common/NameKeyGenerator.h"
#include "GameLogic/AI.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/SidesList.h"
#include "GameLogic/TerrainLogic.h"
#include "W3DDevice/GameClient/FlatHeightMap.h"
#include "W3DDevice/GameClient/W3DProjectedShadow.h"
#include "W3DDevice/GameClient/W3DShadow.h"
#include "W3DDevice/GameClient/WorldHeightMap.h"
#include "WW3D2/assetmgr.h"
#include "WW3D2/camera.h"
#include "WW3D2/matpass.h"
#include "WW3D2/rinfo.h"
#include "WW3D2/texproject.h"
#include "WW3D2/ww3d.h"

extern const FrustumClass * shadowCameraFrustum;

namespace
{

constexpr int MAP_WIDTH = 21;

// The point (0, 0) is in the middle of the map.
class PlainMap : public WorldHeightMap
{
public:
    PlainMap()
    {
        m_numEdgeTextureClasses = 0;
        m_numEdgeTiles = 0;
        m_alphaEdgeTex = nullptr;
        m_width = MAP_WIDTH;
        m_height = MAP_WIDTH;
        m_borderSize = MAP_WIDTH / 2;
        m_dataSize = m_width * m_height;
        m_data = MSGNEW("WorldHeightMap") UnsignedByte[m_dataSize];
        m_flipStateWidth = (m_width + 7) / 8;
        m_cellFlipState = MSGNEW("WorldHeightMap") UnsignedByte[m_flipStateWidth * m_height];
        std::memset(m_cellFlipState, 0x55, m_flipStateWidth * m_height);
        m_drawWidthX = m_width;
        m_drawHeightY = m_height;
        Set_Height(0);
    }

    void Set_Height(UnsignedByte height) { std::memset(m_data, height, m_dataSize); }
};

class ShadowTerrain : public FlatHeightMapRenderObjClass
{
public:
    ShadowTerrain() { m_map = NEW_REF(PlainMap, ()); }
    PlainMap * Get_Plain_Map() { return static_cast<PlainMap *>(m_map); }
};

// A world without any objects.
class EmptyWorld : public TerrainLogic
{
public:
    void getExtent(Region3D * extent) const override { extent->zero(); }
};

// The pictures have no files. "quarters" has a color in each corner, and any other one is plain white.
class PictureManager : public WW3DAssetManager
{
public:
    ~PictureManager() override { REF_PTR_RELEASE(m_quarters); REF_PTR_RELEASE(m_white); }

    void Create_Pictures(TextureClass * quarters, TextureClass * white)
    {
        m_quarters = quarters;
        m_white = white;
    }

    TextureClass * Get_Texture(const char * name, MipCountType, WW3DFormat, bool, TextureBaseClass::TexAssetType, bool) override
    {
        TextureClass * texture = std::strcmp(name, "quarters.tga") == 0 ? m_quarters : m_white;
        texture->Add_Ref();
        return texture;
    }

private:
    TextureClass * m_quarters = nullptr;
    TextureClass * m_white = nullptr;
};

// An object that is 40 units wide. It draws a black square of the same size.
class PlainObject : public RenderObjClass
{
public:
    RenderObjClass * Clone() const override { return nullptr; }
    void Render(RenderInfoClass &) override
    {
        ++m_times_drawn;
        ShaderClass shader = ShaderClass::_PresetOpaqueShader;
        shader.Set_Texturing(ShaderClass::TEXTURING_DISABLE);
        shader.Set_Cull_Mode(ShaderClass::CULL_MODE_DISABLE);
        Renderer::Set_Transform(RenderTransform_World, Get_Transform());
        Renderer::Set_Shader(shader);
        Renderer::Set_Material(m_material);
        Renderer::Set_Texture(0, nullptr);
        Renderer::Set_Vertex_Buffer(m_vertices);
        Renderer::Set_Index_Buffer(m_indices, 0);
        Renderer::Draw_Triangles(0, 2, 0, 4);
    }
    const char * Get_Name() const override { return "Object"; }
    void Get_Obj_Space_Bounding_Sphere(SphereClass & sphere) const override { sphere.Init(Vector3(0, 0, 0), 30.0f); }
    void Get_Obj_Space_Bounding_Box(AABoxClass & box) const override { box.Init(Vector3(0, 0, 0), Vector3(20, 20, 10)); }

    DX8VertexBufferClass * m_vertices = nullptr;
    DX8IndexBufferClass * m_indices = nullptr;
    VertexMaterialClass * m_material = nullptr;
    int m_times_drawn = 0;
};

} // namespace

// A camera 50 units above a gray ground looks straight down, and one pixel is about 3.4 units wide. The decals are 40 units
// wide, and their middle is in the middle of the picture.
class W3DProjectedShadowTest : public RendererTest
{
protected:
    static constexpr std::uint32_t RED = 0xffff0000;
    static constexpr std::uint32_t GREEN = 0xff00ff00;
    static constexpr std::uint32_t BLUE = 0xff0000ff;
    static constexpr std::uint32_t WHITE = 0xffffffff;
    static constexpr std::uint32_t GROUND = 0xff808080;
    static constexpr int NEAR_SIDE = 5;
    static constexpr int FAR_SIDE = 11;

    static void SetUpTestSuite()
    {
        ASSERT_EQ(TheNameKeyGenerator, nullptr);
        ASSERT_EQ(TheSidesList, nullptr);
        TheNameKeyGenerator = NEW NameKeyGenerator;
        TheNameKeyGenerator->init();
        TheSidesList = NEW SidesList;
    }

    static void TearDownTestSuite()
    {
        delete TheSidesList;
        TheSidesList = nullptr;
        delete TheNameKeyGenerator;
        TheNameKeyGenerator = nullptr;
    }

    void SetUp() override
    {
        ASSERT_NE(TheGlobalData, nullptr);
        ASSERT_EQ(TheTerrainRenderObject, nullptr);
        ASSERT_EQ(TheTerrainLogic, nullptr);
        ASSERT_EQ(TheGameLogic, nullptr);
        ASSERT_EQ(TheAI, nullptr);
        ASSERT_EQ(ThePartitionManager, nullptr);
        ASSERT_EQ(WW3DAssetManager::Get_Instance(), nullptr);
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        m_used_shadow_decals = TheGlobalData->m_useShadowDecals;
        TheWritableGlobalData->m_useShadowDecals = TRUE;
        m_is_ready_for_shadows = true;

        m_pictures = NEW PictureManager;
        // As in the game, the pictures have a border that leaves the ground as it is, because it repeats around the decal.
        TextureClass * quarters = NEW_REF(TextureClass, (64, 64, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1));
        Fill(quarters, [](std::uint32_t x, std::uint32_t y) {
            return Is_Border(x, y) ? 0x00ffffff : y < 32 ? (x < 32 ? RED : GREEN) : (x < 32 ? BLUE : 0x00ffffff);
        });
        TextureClass * white = NEW_REF(TextureClass, (64, 64, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1));
        Fill(white, [](std::uint32_t x, std::uint32_t y) { return Is_Border(x, y) ? 0 : WHITE; });
        m_pictures->Create_Pictures(quarters, white);

        TheAI = NEW AI;
        TheGameLogic = NEW GameLogic;
        TheTerrainLogic = NEW EmptyWorld;
        ThePartitionManager = NEW PartitionManager;
        ThePartitionManager->init();
        const Bool was_headless = TheGlobalData->m_headless;
        TheWritableGlobalData->m_headless = TRUE;
        m_terrain = NEW_REF(ShadowTerrain, ());
        TheTerrainRenderObject = m_terrain;
        TheWritableGlobalData->m_headless = was_headless;

        m_camera = NEW_REF(CameraClass, ());
        m_camera->Set_Transform(Matrix3D(Vector3(0, 0, 50)));
        shadowCameraFrustum = &m_camera->Get_Frustum();
        m_object = NEW_REF(PlainObject, ());
        m_object->Set_Visible(true);

        TheW3DShadowManager = NEW W3DShadowManager;
        ASSERT_TRUE(TheW3DShadowManager->init());
        TheW3DShadowManager->setLightPosition(0, -10000, 0, 10000);
    }

    void TearDown() override
    {
        if (TheW3DShadowManager != nullptr)
        {
            TheW3DShadowManager->removeAllShadows();
            TheW3DShadowManager->Reset();
            delete TheW3DShadowManager;
            TheW3DShadowManager = nullptr;
        }
        shadowCameraFrustum = nullptr;
        REF_PTR_RELEASE(m_object);
        REF_PTR_RELEASE(m_camera);
        REF_PTR_RELEASE(TheTerrainRenderObject);
        // This deletes the world and the partition manager too.
        delete TheGameLogic;
        TheGameLogic = nullptr;
        delete TheAI;
        TheAI = nullptr;
        delete m_pictures;
        if (m_is_ready_for_shadows)
        {
            TheWritableGlobalData->m_useShadowDecals = m_used_shadow_decals;
        }
        RendererTest::TearDown();
    }

    // The picture of a projected shadow is only drawn when all of WW3D is ready.
    bool Init_Renderer() override { return WW3D::Init(m_window) == WW3D_ERROR_OK; }
    void Shutdown_Renderer() override { WW3D::Shutdown(); }

    static bool Is_Border(std::uint32_t x, std::uint32_t y) { return x == 0 || y == 0 || x == 63 || y == 63; }

    static Shadow::ShadowTypeInfo Get_Info(ShadowType type, const char * name)
    {
        Shadow::ShadowTypeInfo info;
        info.m_type = type;
        strlcpy(info.m_ShadowName, name, ARRAY_SIZE(info.m_ShadowName));
        info.m_sizeX = 40.0f;
        info.m_sizeY = 40.0f;
        return info;
    }

    static Shadow * Add_Decal(ShadowType type, const char * name, Color color)
    {
        Shadow::ShadowTypeInfo info = Get_Info(type, name);
        Shadow * decal = TheProjectedShadowManager->addDecal(&info);
        decal->setPosition(0, 0, 0);
        decal->setAngle(0);
        decal->setColor(color);
        return decal;
    }

    int Draw_Shadows()
    {
        Renderer::Clear(true, true, Vector3(128 / 255.0f, 128 / 255.0f, 128 / 255.0f), 1.0f);
        Matrix4x4 projection(true);
        projection.Init_Perspective(1.0f, 1.0f, 1.0f, 100.0f);
        Renderer::Set_Transform(RenderTransform_Projection, projection);
        Renderer::Set_Transform(RenderTransform_View, Matrix3D(Vector3(0, 0, -50)));
        RenderInfoClass info(*m_camera);
        TheW3DProjectedShadowManager->prepareShadows();
        return TheW3DProjectedShadowManager->renderShadows(info);
    }

    // The colors are those of the corners, row by row from the top left one.
    void Expect_Quarters(std::uint32_t top_left, std::uint32_t top_right, std::uint32_t bottom_left, std::uint32_t bottom_right)
    {
        Renderer::Begin_Scene();
        EXPECT_EQ(Draw_Shadows(), 1);
        Expect_Color(Finish(NEAR_SIDE, NEAR_SIDE), top_left);
        Expect_Color(Finish(FAR_SIDE, NEAR_SIDE), top_right);
        Expect_Color(Finish(NEAR_SIDE, FAR_SIDE), bottom_left);
        Expect_Color(Finish(FAR_SIDE, FAR_SIDE), bottom_right);
        // Nothing is drawn outside of the decal.
        Expect_Color(Finish(1, SIZE / 2), GROUND);
        Expect_Color(Finish(SIZE - 1, SIZE / 2), GROUND);
        Renderer::End_Scene(false);
    }

    PictureManager * m_pictures = nullptr;
    ShadowTerrain * m_terrain = nullptr;
    CameraClass * m_camera = nullptr;
    PlainObject * m_object = nullptr;
    Bool m_used_shadow_decals = FALSE;
    bool m_is_ready_for_shadows = false;
};

TEST_F(W3DProjectedShadowTest, DrawsAlphaDecal)
{
    Add_Decal(SHADOW_ALPHA_DECAL, "quarters", 0xffffff);
    Expect_Quarters(RED, GREEN, BLUE, GROUND);
    Expect_Quarters(RED, GREEN, BLUE, GROUND);
}

TEST_F(W3DProjectedShadowTest, DrawsAlphaDecalInColor)
{
    Shadow * decal = Add_Decal(SHADOW_ALPHA_DECAL, "quarters", 0x80ff00);
    decal->setOpacity(128);
    Expect_Quarters(0xff804040, 0xff40c040, 0xff404040, GROUND);
}

TEST_F(W3DProjectedShadowTest, TurnsDecal)
{
    Add_Decal(SHADOW_ALPHA_DECAL, "quarters", 0xffffff)->setAngle(PI / 2);
    Expect_Quarters(GREEN, GROUND, RED, BLUE);
}

TEST_F(W3DProjectedShadowTest, AddsDecalToGround)
{
    Add_Decal(SHADOW_ADDITIVE_DECAL, "white", 0x000020);
    Expect_Quarters(0xff8080a0, 0xff8080a0, 0xff8080a0, 0xff8080a0);
}

// Decals of different kinds are drawn one after the other from the same buffers.
TEST_F(W3DProjectedShadowTest, DrawsDecalsOfTwoKinds)
{
    Shadow * left = Add_Decal(SHADOW_ALPHA_DECAL, "white", 0xff0000);
    left->setSize(14, 14);
    left->setPosition(-14, 0, 0);
    Shadow * right = Add_Decal(SHADOW_ADDITIVE_DECAL, "white", 0x000020);
    right->setSize(8, 8);
    right->setPosition(14, 0, 0);
    Renderer::Begin_Scene();
    EXPECT_EQ(Draw_Shadows(), 2);
    Expect_Color(Finish(4), RED);
    // The last triangles of the second decal are here.
    Expect_Color(Finish(4, SIZE / 2 - 1), RED);
    Expect_Color(Finish(), GROUND);
    Expect_Color(Finish(12), GROUND + 0x20);
    Renderer::End_Scene(false);
}

// The lowest row of the picture of a shadow is the farthest one.
TEST_F(W3DProjectedShadowTest, DarkensGroundUnderObject)
{
    Shadow::ShadowTypeInfo info = Get_Info(SHADOW_DECAL, "quarters");
    ASSERT_NE(TheW3DShadowManager->addShadow(m_object, &info), nullptr);
    Expect_Quarters(0xff000080, GROUND, 0xff800000, 0xff008000);
    m_object->Set_Visible(false);
    Renderer::Begin_Scene();
    EXPECT_EQ(Draw_Shadows(), 0);
    Expect_Color(Finish(NEAR_SIDE, NEAR_SIDE), GROUND);
    Renderer::End_Scene(false);
}

// A decal on a hill is closer to the camera, so it covers more of the picture.
TEST_F(W3DProjectedShadowTest, FollowsHeightOfGround)
{
    Add_Decal(SHADOW_ALPHA_DECAL, "white", 0xffffff);
    Expect_Quarters(WHITE, WHITE, WHITE, WHITE);
    m_terrain->Get_Plain_Map()->Set_Height(24);
    Renderer::Begin_Scene();
    Draw_Shadows();
    Expect_Color(Finish(1, SIZE / 2), WHITE);
    Renderer::End_Scene(false);
}

// The decals fill the vertices and the indices more than once. Each of them adds one to the blue of every pixel.
TEST_F(W3DProjectedShadowTest, DrawsMoreDecalsThanBuffersHold)
{
    for (int i = 0; i < 100; ++i)
    {
        Add_Decal(SHADOW_ADDITIVE_DECAL, "white", 0x000001)->setSize(1000, 1000);
    }
    Renderer::Begin_Scene();
    EXPECT_EQ(Draw_Shadows(), 100);
    for (int i = 0; i < SIZE; i += 5)
    {
        Expect_Color(Finish(i, i), GROUND + 100);
    }
    Renderer::End_Scene(false);
}

TEST_F(W3DProjectedShadowTest, SurvivesDeviceReset)
{
    Add_Decal(SHADOW_ALPHA_DECAL, "quarters", 0xffffff);
    Expect_Quarters(RED, GREEN, BLUE, GROUND);
    TheW3DShadowManager->ReleaseResources();
    ASSERT_TRUE(TheW3DShadowManager->ReAcquireResources());
    Expect_Quarters(RED, GREEN, BLUE, GROUND);
}

// The picture of a projected shadow shows its object black on white, as the light sees it. It is made anew only when the
// light moves.
TEST_F(W3DProjectedShadowTest, DrawsPictureOfObject)
{
    VertexMaterialClass * black = NEW_REF(VertexMaterialClass, ());
    black->Set_Lighting(true);
    black->Set_Ambient(0.0f, 0.0f, 0.0f);
    black->Set_Diffuse(0.0f, 0.0f, 0.0f);
    m_object->m_vertices = m_vertices;
    m_object->m_indices = m_indices;
    m_object->m_material = black;
    m_object->Set_Transform(Matrix3D(Vector3(1, 0, 15)));
    TheW3DShadowManager->setLightPosition(0, -1000, 0, 10000);
    W3DProjectedShadow * shadow = TheW3DProjectedShadowManager->addShadow(m_object, nullptr, nullptr);
    ASSERT_NE(shadow, nullptr);

    TheW3DProjectedShadowManager->updateRenderTargetTextures();
    TheW3DProjectedShadowManager->updateRenderTargetTextures();
    EXPECT_EQ(m_object->m_times_drawn, 1);
    SurfaceClass * picture = shadow->getShadowProjector()->Peek_Material_Pass()->Peek_Texture(0)->Get_Surface_Level();
    int pitch = 0;
    const unsigned char * bytes = static_cast<const unsigned char *>(picture->Lock(&pitch));
    std::uint32_t corner = 0;
    std::uint32_t middle = 0;
    std::memcpy(&corner, bytes + 2 * pitch + 2 * 4, sizeof(corner));
    std::memcpy(&middle, bytes + 256 * pitch + 256 * 4, sizeof(middle));
    picture->Unlock();
    REF_PTR_RELEASE(picture);
    Expect_Color(corner, WHITE);
    Expect_Color(middle, BLACK);

    Renderer::Begin_Scene();
    EXPECT_EQ(Draw_Shadows(), 1);
    // The ground only counts the shadow in the stencil buffer. Its color stays, because the picture is added to white.
    Expect_Color(Finish(), GROUND);
    Renderer::End_Scene(false);

    TheW3DShadowManager->setLightPosition(0, 1000, 0, 10000);
    TheW3DProjectedShadowManager->updateRenderTargetTextures();
    EXPECT_EQ(m_object->m_times_drawn, 2);
    REF_PTR_RELEASE(black);
}

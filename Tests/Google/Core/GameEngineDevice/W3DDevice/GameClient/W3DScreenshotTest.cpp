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
#include "GameClient/GameText.h"
#include "GameClient/InGameUI.h"
#include "W3DDevice/GameClient/W3DScreenshot.h"
#include "WWLib/thread.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#include <stb_image.h>

#include <chrono>
#include <cstdarg>
#include <filesystem>
#include <string>
#include <vector>

#include <unistd.h>

namespace
{

// Gives the test a place for the files, as a new user of the game has it.
template <AsciiString GlobalData::*Member>
struct UserDataAccess
{
    friend AsciiString & Get_User_Data_Path(GlobalData & data) { return data.*Member; }
};
AsciiString & Get_User_Data_Path(GlobalData & data);
template struct UserDataAccess<&GlobalData::m_userDataDir>;

class PlainText : public GameTextInterface
{
public:
    void init() override {}
    void reset() override {}
    void update() override {}
    UnicodeString fetch(const Char *, Bool *) override { return UnicodeString(u"Saved %s"); }
    UnicodeString fetch(AsciiString, Bool *) override { return UnicodeString(); }
    UnicodeString fetchFormat(const Char *, ...) override { return UnicodeString(); }
    UnicodeString fetchOrSubstitute(const Char *, const WideChar *) override { return UnicodeString(); }
    UnicodeString fetchOrSubstituteFormat(const Char *, const WideChar *, ...) override { return UnicodeString(); }
    UnicodeString fetchOrSubstituteFormatVA(const Char *, const WideChar *, va_list) override { return UnicodeString(); }
    AsciiStringVec & getStringsWithLabelPrefix(AsciiString) override { return m_strings; }
    void initMapStringFile(const AsciiString &) override {}

private:
    AsciiStringVec m_strings;
};

class MessageList : public InGameUI
{
public:
    void draw() override {}
    View * createView(bool) override { return nullptr; }
    void message(AsciiString, ...) override {}
    void message(UnicodeString, ...) override;

    std::vector<std::string> m_names;
};

void MessageList::message(UnicodeString format, ...)
{
    va_list args;
    va_start(args, format);
    const std::u16string name = va_arg(args, const WideChar *);
    va_end(args);
    m_names.emplace_back(name.begin(), name.end());
}

class W3DScreenshotTest : public RendererTest
{
protected:
    void SetUp() override
    {
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        ASSERT_EQ(TheInGameUI, nullptr);
        ASSERT_EQ(TheGameText, nullptr);
        m_folder = std::filesystem::temp_directory_path() / ("screenshot_test_" + std::to_string(getpid()));
        std::filesystem::create_directory(m_folder);
        m_old_path = TheGlobalData->getPath_UserData();
        Get_User_Data_Path(*TheWritableGlobalData) = (m_folder.string() + "\\").c_str(); // The game adds the separator of Windows.
        // The destructor needs the whole user interface, so all tests share one that is never deleted.
        static MessageList * const messages = NEW MessageList;
        messages->m_names.clear();
        m_messages = messages;
        TheInGameUI = m_messages;
        TheGameText = NEW PlainText;
    }

    void TearDown() override
    {
        if (m_messages != nullptr)
        {
            delete TheGameText;
            TheGameText = nullptr;
            TheInGameUI = nullptr;
            Get_User_Data_Path(*TheWritableGlobalData) = m_old_path;
            std::filesystem::remove_all(m_folder);
        }
        RendererTest::TearDown();
    }

    // The colors of the four quarters are red, green, blue and white.
    static void Draw_Picture()
    {
        Renderer::Begin_Scene();
        const Vector3 colors[4] = {Vector3(1, 0, 0), Vector3(0, 1, 0), Vector3(0, 0, 1), Vector3(1, 1, 1)};
        for (int i = 0; i < 4; ++i)
        {
            RenderViewport viewport = {};
            viewport.x = (i & 1) * SIZE / 2;
            viewport.y = (i >> 1) * SIZE / 2;
            viewport.width = SIZE / 2;
            viewport.height = SIZE / 2;
            viewport.max_z = 1.0f;
            Renderer::Set_Viewport(viewport);
            Renderer::Clear(true, true, colors[i], 1.0f);
        }
        Renderer::End_Scene(true); // The game takes the picture after it was shown.
    }

    void Wait_For_Messages(std::size_t count)
    {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (m_messages->m_names.size() < count && std::chrono::steady_clock::now() < end)
        {
            ThreadClass::Sleep_Ms(1);
            W3D_UpdateScreenshotMessages();
        }
        ASSERT_EQ(m_messages->m_names.size(), count);
    }

    void Check_File(const std::string & name, int tolerance)
    {
        const std::string path = (m_folder / "Screenshots" / name).string();
        int width = 0;
        int height = 0;
        int channels = 0;
        unsigned char * pixels = stbi_load(path.c_str(), &width, &height, &channels, 3);
        ASSERT_NE(pixels, nullptr) << path;
        EXPECT_EQ(width, SIZE);
        EXPECT_EQ(height, SIZE);
        const int colors[4][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}};
        for (int i = 0; i < width * height; ++i)
        {
            const int quarter = (i % width >= SIZE / 2 ? 1 : 0) + (i / width >= SIZE / 2 ? 2 : 0);
            for (int j = 0; j < 3; ++j)
            {
                EXPECT_NEAR(pixels[i * 3 + j], colors[quarter][j], tolerance) << i << " " << j;
            }
        }
        stbi_image_free(pixels);
    }

    std::filesystem::path m_folder;
    AsciiString m_old_path;
    MessageList * m_messages = nullptr;
};

} // namespace

TEST_F(W3DScreenshotTest, SavesPng)
{
    Draw_Picture();
    W3D_TakeCompressedScreenshot(SCREENSHOT_PNG, 0);
    Wait_For_Messages(1);
    int numbers[7] = {};
    int length = 0;
    const std::string & name = m_messages->m_names[0];
    EXPECT_EQ(std::sscanf(name.c_str(), "sshot_%4d%2d%2d_%2d%2d%2d_%3d.png%n", &numbers[0], &numbers[1], &numbers[2], &numbers[3], &numbers[4], &numbers[5], &numbers[6], &length), 7);
    EXPECT_EQ(length, int(name.size())) << name;
    Check_File(name, 0);
}

TEST_F(W3DScreenshotTest, SavesJpeg)
{
    Draw_Picture();
    W3D_TakeCompressedScreenshot(SCREENSHOT_JPEG, 100);
    Wait_For_Messages(1);
    EXPECT_EQ(std::filesystem::path(m_messages->m_names[0]).extension(), ".jpg");
    Check_File(m_messages->m_names[0], 6);
}

TEST_F(W3DScreenshotTest, SavesSeveralAtOnce)
{
    Draw_Picture();
    for (int i = 0; i < 8; ++i)
    {
        W3D_TakeCompressedScreenshot(SCREENSHOT_PNG, 0);
        ThreadClass::Sleep_Ms(2); // The name contains the time in milliseconds.
    }
    Wait_For_Messages(8);
    for (const std::string & name : m_messages->m_names)
    {
        Check_File(name, 0);
    }
}

TEST_F(W3DScreenshotTest, ShowsNoMessageWithoutFile)
{
    std::filesystem::remove_all(m_folder);
    Draw_Picture();
    W3D_TakeCompressedScreenshot(SCREENSHOT_PNG, 0);
    ThreadClass::Sleep_Ms(300);
    W3D_UpdateScreenshotMessages();
    EXPECT_TRUE(m_messages->m_names.empty());
}

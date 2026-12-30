#ifndef NOMINMAX
#define NOMINMAX
#endif

#ifdef _WIN32
#include <windows.h>
#endif

#include <SFML/Graphics.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>
#include <TGUI/TGUI.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
constexpr unsigned int WindowWidth = 1440;
constexpr unsigned int WindowHeight = 900;

struct Palette
{
    sf::Color background;
    sf::Color sidebar;
    sf::Color surface;
    sf::Color raised;
    sf::Color border;
    sf::Color primary;
    sf::Color secondary;
    sf::Color muted;
    sf::Color accent;
    sf::Color positive;
    sf::Color negative;
    sf::Color inverse;
};

const Palette BrightPalette{
    {244, 243, 239}, {250, 249, 246}, {255, 255, 252}, {238, 236, 229}, {224, 221, 212},
    {38, 37, 33}, {86, 84, 77}, {126, 124, 116}, {157, 119, 52}, {49, 135, 80},
    {171, 117, 52}, {255, 255, 255}};
const Palette DarkPalette{
    {17, 18, 19}, {20, 21, 22}, {25, 27, 28}, {31, 33, 34}, {48, 50, 49},
    {237, 235, 228}, {173, 174, 167}, {137, 140, 137}, {211, 170, 91}, {119, 190, 143},
    {211, 170, 91}, {26, 24, 19}};

enum class Tone { Primary, Secondary, Muted, Accent, Positive, Negative };
enum class ButtonRole { Primary, Secondary, Navigation, Choice };
enum class ChoiceGroup { None, Theme, Language, Display };

struct UiElement
{
    tgui::Label::Ptr label;
    tgui::Button::Ptr button;
    std::string english;
    std::string persian;
    float x{};
    float y{};
    float width{};
    float height{};
    unsigned int textSize{14};
    Tone tone{Tone::Primary};
    ButtonRole buttonRole{ButtonRole::Secondary};
    ChoiceGroup choiceGroup{ChoiceGroup::None};
    int choiceValue{-1};
    int navigationIndex{-1};
    bool bold{};
    bool wrapText{};
    std::unique_ptr<sf::Texture> textTexture;
    std::unique_ptr<sf::Sprite> textSprite;
};

enum class CuttingMeasurement : std::size_t
{
    TotalWeight,
    RequestedWeights,
    Length,
    HeightAtEndA,
    HeightAtEndB,
    Purity,
    Count
};

struct CuttingInput
{
    tgui::EditBox::Ptr widget;
    float x{};
    float y{};
    float width{};
    float height{};
};

struct CuttingPlan
{
    bool valid{};
    double length{};
    double heightAtA{};
    double heightAtB{};
    double purity{};
    std::vector<double> targetWeightsAt750;
    std::vector<double> sourcePieceWeights;
    std::vector<double> distancesFromA;
};

struct DiagramAnnotation
{
    std::string english;
    std::string persian;
    float centerX{};
    float y{};
    unsigned int textSize{};
    std::unique_ptr<sf::Texture> textTexture;
    std::unique_ptr<sf::Sprite> textSprite;
};

constexpr float CuttingDiagramBarX = 380.f;
constexpr float CuttingDiagramBarWidth = 600.f;
constexpr float CuttingTopViewY = 550.f;
constexpr float CuttingTopViewHeight = 125.f;
constexpr float CuttingProfileBottom = 810.f;
constexpr float CuttingProfileHeight = 70.f;
constexpr float CuttingLegendY = 697.f;
constexpr std::size_t CuttingCutsPerPage = 3;
constexpr float CuttingResultX = 1050.f;
constexpr float CuttingResultWidth = 300.f;
constexpr float CuttingResultY = 558.f;
constexpr float CuttingPageControlsY = 755.f;
constexpr float CuttingAssumptionY = 800.f;

constexpr std::size_t CuttingInputCount = static_cast<std::size_t>(CuttingMeasurement::Count);

bool darkMode = false;
bool persianLanguage = true;
bool settingsVisible = false;
bool cuttingFeatureVisible = false;
bool placeholderSectionVisible = false;
bool borderlessFullscreen = false;
std::optional<std::filesystem::path> appSettingsFile;
float uiScale = 1.f;
float canvasWidth = static_cast<float>(WindowWidth);
float canvasHeight = static_cast<float>(WindowHeight);
int selectedNavigation = 0;
std::size_t pageTitleElement = 0;
std::size_t pageSubtitleElement = 0;
std::vector<UiElement> elements;
std::vector<tgui::Widget::Ptr> sidebarWidgets;
std::vector<tgui::Widget::Ptr> dashboardWidgets;
std::vector<tgui::Widget::Ptr> settingsWidgets;
std::vector<tgui::Widget::Ptr> cuttingWidgets;
std::vector<tgui::Widget::Ptr> placeholderWidgets;
std::vector<tgui::Widget::Ptr>* currentWidgets = nullptr;
std::array<CuttingInput, CuttingInputCount> cuttingInputs;
std::size_t cuttingResultElement{};
std::size_t cuttingCutLegendElement{};
std::size_t placeholderTitleElement{};
tgui::Button::Ptr previousCutPageButton;
tgui::Button::Ptr nextCutPageButton;
bool cuttingOutputActive{};
CuttingPlan cuttingPlan;
std::size_t cuttingPageIndex{};
std::vector<DiagramAnnotation> cuttingAnnotations;

void reportSettingsProblem(const wchar_t* message)
{
#ifdef _WIN32
    MessageBoxW(nullptr, message, L"GOMA Settings", MB_OK | MB_ICONWARNING);
#else
    std::wcerr << message << '\n';
#endif
}

std::optional<std::filesystem::path> resolveSettingsFile()
{
#ifdef _WIN32
    const DWORD requiredSize = GetEnvironmentVariableW(L"APPDATA", nullptr, 0);
    if (requiredSize == 0)
    {
        reportSettingsProblem(L"Could not locate the user settings folder.");
        return std::nullopt;
    }

    std::wstring appData(static_cast<std::size_t>(requiredSize), L'\0');
    const DWORD written = GetEnvironmentVariableW(L"APPDATA", appData.data(), requiredSize);
    if (written == 0 || written >= requiredSize)
    {
        reportSettingsProblem(L"Could not read the user settings folder.");
        return std::nullopt;
    }
    appData.resize(written);
    return std::filesystem::path(appData) / L"Goma" / L"settings.ini";
#else
    const char* configHome = std::getenv("XDG_CONFIG_HOME");
    const char* home = std::getenv("HOME");
    if (configHome && *configHome)
        return std::filesystem::path(configHome) / "Goma" / "settings.ini";
    if (home && *home)
        return std::filesystem::path(home) / ".config" / "Goma" / "settings.ini";

    reportSettingsProblem(L"Could not locate the user settings folder.");
    return std::nullopt;
#endif
}

void loadSettings()
{
    appSettingsFile = resolveSettingsFile();
    if (!appSettingsFile)
        return;

    std::error_code error;
    const bool exists = std::filesystem::exists(*appSettingsFile, error);
    if (error)
    {
        reportSettingsProblem(L"Could not check the saved GOMA settings. Defaults will be used.");
        return;
    }
    if (!exists)
        return;

    std::ifstream input(*appSettingsFile);
    if (!input)
    {
        reportSettingsProblem(L"Could not read the saved GOMA settings. Defaults will be used.");
        return;
    }

    bool loadedDarkMode = false;
    bool loadedPersianLanguage = true;
    bool loadedFullscreen = false;
    bool hasTheme = false;
    bool hasLanguage = false;
    bool hasDisplay = false;
    bool valid = true;
    std::string line;
    while (std::getline(input, line))
    {
        const std::size_t separator = line.find('=');
        if (separator == std::string::npos)
        {
            valid = false;
            break;
        }

        const std::string key = line.substr(0, separator);
        const std::string value = line.substr(separator + 1);
        if (key == "theme" && !hasTheme)
        {
            if (value == "dark")
                loadedDarkMode = true;
            else if (value == "bright")
                loadedDarkMode = false;
            else
                valid = false;
            hasTheme = true;
        }
        else if (key == "language" && !hasLanguage)
        {
            if (value == "fa")
                loadedPersianLanguage = true;
            else if (value == "en")
                loadedPersianLanguage = false;
            else
                valid = false;
            hasLanguage = true;
        }
        else if (key == "display" && !hasDisplay)
        {
            if (value == "fullscreen")
                loadedFullscreen = true;
            else if (value == "windowed")
                loadedFullscreen = false;
            else
                valid = false;
            hasDisplay = true;
        }
        else
            valid = false;

        if (!valid)
            break;
    }

    if (input.bad() || !valid || !hasTheme || !hasLanguage || !hasDisplay)
    {
        reportSettingsProblem(L"Saved GOMA settings are invalid. Defaults will be used.");
        return;
    }

    darkMode = loadedDarkMode;
    persianLanguage = loadedPersianLanguage;
    borderlessFullscreen = loadedFullscreen;
}

void saveSettings()
{
    if (!appSettingsFile)
        return;

    std::error_code error;
    std::filesystem::create_directories(appSettingsFile->parent_path(), error);
    if (error)
    {
        reportSettingsProblem(L"Could not create the GOMA settings folder.");
        return;
    }

    std::ofstream output(*appSettingsFile, std::ios::trunc);
    if (!output)
    {
        reportSettingsProblem(L"Could not save the GOMA settings.");
        return;
    }

    output << "theme=" << (darkMode ? "dark" : "bright") << '\n'
           << "language=" << (persianLanguage ? "fa" : "en") << '\n'
           << "display=" << (borderlessFullscreen ? "fullscreen" : "windowed") << '\n';
    output.flush();
    if (!output)
        reportSettingsProblem(L"Could not finish saving the GOMA settings.");
}

std::size_t cuttingPageStart()
{
    return cuttingPageIndex * CuttingCutsPerPage;
}

std::size_t cuttingPageEnd()
{
    return std::min(cuttingPageStart() + CuttingCutsPerPage, cuttingPlan.distancesFromA.size());
}

std::size_t cuttingPageCount()
{
    return (cuttingPlan.distancesFromA.size() + CuttingCutsPerPage - 1) / CuttingCutsPerPage;
}

void updateCuttingPageControls()
{
    if (!previousCutPageButton || !nextCutPageButton)
        return;

    const std::size_t pageCount = cuttingPageCount();
    const bool multiplePages = cuttingFeatureVisible && cuttingPlan.valid && pageCount > 1;
    previousCutPageButton->setVisible(multiplePages && cuttingPageIndex > 0);
    nextCutPageButton->setVisible(multiplePages && cuttingPageIndex + 1 < pageCount);
}

const Palette& palette()
{
    return darkMode ? DarkPalette : BrightPalette;
}

tgui::Color guiColor(sf::Color color)
{
    return {color.r, color.g, color.b, color.a};
}

sf::Color colorFor(Tone tone)
{
    const Palette& colors = palette();
    switch (tone)
    {
    case Tone::Primary: return colors.primary;
    case Tone::Secondary: return colors.secondary;
    case Tone::Muted: return colors.muted;
    case Tone::Accent: return colors.accent;
    case Tone::Positive: return colors.positive;
    case Tone::Negative: return colors.negative;
    }
    return colors.primary;
}

float mirroredX(float x, float width)
{
    return persianLanguage ? canvasWidth - x - width : x;
}

#ifdef _WIN32
struct GdiContext
{
    HDC screen{GetDC(nullptr)};
    HDC dc{screen ? CreateCompatibleDC(screen) : nullptr};
    HFONT font{};
    HGDIOBJ previousFont{};
    HBITMAP bitmap{};
    HGDIOBJ previousBitmap{};
    void* pixels{};

    ~GdiContext()
    {
        if (dc && previousFont)
            SelectObject(dc, previousFont);
        if (dc && previousBitmap)
            SelectObject(dc, previousBitmap);
        if (font)
            DeleteObject(font);
        if (bitmap)
            DeleteObject(bitmap);
        if (dc)
            DeleteDC(dc);
        if (screen)
            ReleaseDC(nullptr, screen);
    }
};

std::wstring toWide(const std::string& utf8)
{
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
                                         static_cast<int>(utf8.size()), nullptr, 0);
    if (size <= 0)
        throw std::runtime_error("Persian text is not valid UTF-8.");

    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
                        static_cast<int>(utf8.size()), result.data(), size);
    return result;
}

sf::Image renderTextImage(const std::string& value, unsigned int fontSize, bool bold, bool rightToLeft,
                          unsigned int fixedWidth = 0, unsigned int fixedHeight = 0,
                          bool wrapText = false)
{
    const std::wstring text = toWide(value);
    GdiContext context;
    if (!context.screen || !context.dc)
        throw std::runtime_error("Could not initialize the Windows text renderer.");

    const int fontWeight = bold ? FW_BOLD : (rightToLeft ? FW_MEDIUM : FW_NORMAL);
    context.font = CreateFontW(-static_cast<int>(fontSize), 0, 0, 0, fontWeight,
                               FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, L"Tahoma");
    if (!context.font)
        throw std::runtime_error("Could not create the Tahoma text font.");
    context.previousFont = SelectObject(context.dc, context.font);
    SetBkMode(context.dc, TRANSPARENT);
    SetTextColor(context.dc, RGB(255, 255, 255));

    RECT measured{0, 0, static_cast<LONG>(fixedWidth), 0};
    const UINT lineFlags = wrapText ? DT_WORDBREAK : DT_SINGLELINE;
    const UINT measureFlags = DT_CALCRECT | lineFlags | DT_NOPREFIX |
                              (rightToLeft ? DT_RTLREADING : 0);
    if (DrawTextW(context.dc, text.c_str(), static_cast<int>(text.size()), &measured, measureFlags) == 0)
        throw std::runtime_error("Could not measure Persian text.");

    const unsigned int width = fixedWidth ? fixedWidth :
        static_cast<unsigned int>(std::max(1L, measured.right - measured.left)) + 6u;
    const unsigned int height = fixedHeight ? fixedHeight :
        std::max(fontSize + 6u, static_cast<unsigned int>(std::max(1L, measured.bottom - measured.top)) + 4u);

    BITMAPINFO bitmapInfo{};
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = static_cast<LONG>(width);
    bitmapInfo.bmiHeader.biHeight = -static_cast<LONG>(height);
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;
    context.bitmap = CreateDIBSection(context.screen, &bitmapInfo, DIB_RGB_COLORS,
                                      &context.pixels, nullptr, 0);
    if (!context.bitmap || !context.pixels)
        throw std::runtime_error("Could not create a text image for Persian.");
    context.previousBitmap = SelectObject(context.dc, context.bitmap);
    std::memset(context.pixels, 0, static_cast<std::size_t>(width) * height * 4u);

    RECT bounds{0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
    UINT flags = lineFlags | DT_NOPREFIX | (rightToLeft ? DT_RTLREADING : 0);
    if (wrapText)
        flags |= rightToLeft ? DT_RIGHT : DT_LEFT;
    else
        flags |= fixedWidth ? (DT_CENTER | DT_VCENTER) : (rightToLeft ? DT_RIGHT : DT_LEFT);
    DrawTextW(context.dc, text.c_str(), static_cast<int>(text.size()), &bounds, flags);

    const auto* bgra = static_cast<const std::uint8_t*>(context.pixels);
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(width) * height * 4u);
    for (std::size_t i = 0; i < rgba.size(); i += 4)
    {
        rgba[i] = 255;
        rgba[i + 1] = 255;
        rgba[i + 2] = 255;
        rgba[i + 3] = std::max({bgra[i], bgra[i + 1], bgra[i + 2]});
    }
    return sf::Image({width, height}, rgba.data());
}

void updateTextOverlay(UiElement& element, const std::string& text, sf::Color tint)
{
    const float readabilityScale = persianLanguage ? 1.08f : 1.f;
    const unsigned int fontSize = static_cast<unsigned int>(
        std::max(1l, std::lround(element.textSize * uiScale * readabilityScale)));
    const unsigned int fixedWidth = element.button || element.wrapText
                                        ? static_cast<unsigned int>(std::lround(element.width * uiScale))
                                        : 0u;
    const unsigned int fixedHeight = element.button
                                         ? static_cast<unsigned int>(std::lround(element.height * uiScale))
                                         : 0u;
    const sf::Image image = renderTextImage(text, fontSize, element.bold, persianLanguage,
                                            fixedWidth, fixedHeight, element.wrapText);

    element.textSprite.reset();
    element.textTexture = std::make_unique<sf::Texture>();
    if (!element.textTexture->loadFromImage(image))
        throw std::runtime_error("Could not upload shaped Persian text to an SFML texture.");

    element.textTexture->setSmooth(false);
    element.textSprite = std::make_unique<sf::Sprite>(*element.textTexture);
    const float imageWidth = element.button || element.wrapText ? element.width :
        static_cast<float>(image.getSize().x) / uiScale;
    element.textSprite->setPosition({
        std::round(mirroredX(element.x, imageWidth) * uiScale),
        std::round((element.y + (element.button ? 0.f : -2.f)) * uiScale)});
    element.textSprite->setColor(guiColor(tint));
}
#endif

float outputScale(float value)
{
    return value * uiScale;
}

void drawRect(sf::RenderWindow& window, float x, float y, float width, float height, sf::Color color,
              sf::Color outline = sf::Color::Transparent)
{
    sf::RectangleShape shape({outputScale(width), outputScale(height)});
    shape.setPosition({outputScale(mirroredX(x, width)), outputScale(y)});
    shape.setFillColor(color);
    if (outline != sf::Color::Transparent)
    {
        shape.setOutlineThickness(outputScale(1.f));
        shape.setOutlineColor(outline);
    }
    window.draw(shape);
}

void drawLine(sf::RenderWindow& window, sf::Vector2f start, sf::Vector2f end, sf::Color color, float thickness = 1.f)
{
    if (persianLanguage)
    {
        start.x = canvasWidth - start.x;
        end.x = canvasWidth - end.x;
    }
    start.x = outputScale(start.x);
    start.y = outputScale(start.y);
    end.x = outputScale(end.x);
    end.y = outputScale(end.y);
    thickness = outputScale(thickness);
    const sf::Vector2f delta = end - start;
    sf::RectangleShape segment({std::sqrt(delta.x * delta.x + delta.y * delta.y), thickness});
    segment.setPosition(start);
    segment.setOrigin({0.f, thickness / 2.f});
    segment.setRotation(sf::degrees(std::atan2(delta.y, delta.x) * 180.f / 3.14159265f));
    segment.setFillColor(color);
    window.draw(segment);
}

void drawDimensionArrow(sf::RenderWindow& window, float startX, float endX, float y, sf::Color color)
{
    const float span = endX - startX;
    if (span <= 1.f)
        return;

    const float headLength = std::min(6.f, span / 3.f);
    const float headHeight = std::min(4.f, headLength * 0.7f);
    drawLine(window, {startX, y}, {endX, y}, color, 1.5f);
    drawLine(window, {startX, y}, {startX + headLength, y - headHeight}, color, 1.5f);
    drawLine(window, {startX, y}, {startX + headLength, y + headHeight}, color, 1.5f);
    drawLine(window, {endX, y}, {endX - headLength, y - headHeight}, color, 1.5f);
    drawLine(window, {endX, y}, {endX - headLength, y + headHeight}, color, 1.5f);
}

void drawPolygon(sf::RenderWindow& window, const std::vector<sf::Vector2f>& points,
                 sf::Color color, sf::Color outline = sf::Color::Transparent)
{
    if (points.size() < 3)
        return;

    sf::ConvexShape shape(points.size());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const float x = persianLanguage ? canvasWidth - points[i].x : points[i].x;
        shape.setPoint(i, {outputScale(x), outputScale(points[i].y)});
    }
    shape.setFillColor(color);
    if (outline != sf::Color::Transparent)
    {
        shape.setOutlineThickness(outputScale(1.f));
        shape.setOutlineColor(outline);
    }
    window.draw(shape);
}

void refreshElements();
void refreshDiagramAnnotations();

sf::Color buttonTextColor(const UiElement& element)
{
    const Palette& colors = palette();
    if (element.buttonRole == ButtonRole::Primary)
        return colors.inverse;
    if (element.buttonRole == ButtonRole::Navigation)
        return element.navigationIndex == selectedNavigation ? colors.inverse : colors.secondary;
    if (element.buttonRole == ButtonRole::Choice)
    {
        const int selectedValue = element.choiceGroup == ChoiceGroup::Theme
                                      ? (darkMode ? 1 : 0)
                                      : element.choiceGroup == ChoiceGroup::Language
                                            ? (persianLanguage ? 1 : 0)
                                            : (borderlessFullscreen ? 1 : 0);
        const bool active = element.choiceValue == selectedValue;
        return active ? colors.inverse : colors.primary;
    }
    return colors.primary;
}

tgui::Label::Ptr addLabel(tgui::Gui& gui, std::string english, std::string persian,
                          float x, float y, unsigned int size, Tone tone = Tone::Primary, bool bold = false)
{
    auto label = tgui::Label::create(persianLanguage ? persian : english);
    label->setTextSize(size);
    label->getRenderer()->setTextColor(guiColor(colorFor(tone)));
    if (bold)
        label->getRenderer()->setTextStyle(tgui::TextStyle::Bold);
    gui.add(label);

    UiElement element;
    element.label = label;
    element.english = std::move(english);
    element.persian = std::move(persian);
    element.x = x;
    element.y = y;
    element.textSize = size;
    element.tone = tone;
    element.bold = bold;
    elements.push_back(std::move(element));
    currentWidgets->push_back(label);
    return label;
}

tgui::Label::Ptr addWrappedLabel(tgui::Gui& gui, std::string english, std::string persian,
                                 float x, float y, float width, unsigned int size,
                                 Tone tone = Tone::Primary)
{
    auto label = addLabel(gui, std::move(english), std::move(persian), x, y, size, tone);
    elements.back().width = width;
    elements.back().wrapText = true;
    return label;
}

tgui::Button::Ptr addButton(tgui::Gui& gui, std::string english, std::string persian,
                            float x, float y, float width, float height,
                            ButtonRole role = ButtonRole::Secondary, ChoiceGroup choiceGroup = ChoiceGroup::None,
                            int choiceValue = -1, int navigationIndex = -1)
{
    auto button = tgui::Button::create(persianLanguage ? persian : english);
    button->setSize({width, height});
    button->setTextSize(14);
    auto* renderer = button->getRenderer();
    renderer->setBorders(0);
    gui.add(button);

    UiElement element;
    element.button = button;
    element.english = std::move(english);
    element.persian = std::move(persian);
    element.x = x;
    element.y = y;
    element.width = width;
    element.height = height;
    element.textSize = 14;
    element.buttonRole = role;
    element.choiceGroup = choiceGroup;
    element.choiceValue = choiceValue;
    element.navigationIndex = navigationIndex;
    elements.push_back(std::move(element));
    currentWidgets->push_back(button);
    return button;
}

void updateHeader()
{
    auto& titleElement = elements[pageTitleElement];
    auto& subtitleElement = elements[pageSubtitleElement];
    if (settingsVisible)
    {
        titleElement.english = "Settings";
        titleElement.persian = "تنظیمات";
        subtitleElement.english = "Choose the app appearance and language.";
        subtitleElement.persian = "ظاهر و زبان برنامه را انتخاب کنید.";
    }
    else
    {
        titleElement.english = "Overview";
        titleElement.persian = "نمای کلی";
        subtitleElement.english = "A clear view of today's store activity.";
        subtitleElement.persian = "نمایی سریع از فعالیت امروز فروشگاه.";
    }
    refreshElements();
}

void refreshCuttingInputs()
{
    const Palette& colors = palette();
    for (auto& input : cuttingInputs)
    {
        if (!input.widget)
            continue;

        input.widget->setPosition({outputScale(mirroredX(input.x, input.width)), outputScale(input.y)});
        input.widget->setSize({outputScale(input.width), outputScale(input.height)});
        input.widget->setTextSize(static_cast<unsigned int>(
            std::max(1l, std::lround(14.f * uiScale))));
        auto* renderer = input.widget->getRenderer();
        renderer->setBorders(1);
        renderer->setBackgroundColor(guiColor(colors.surface));
        renderer->setBackgroundColorHover(guiColor(colors.surface));
        renderer->setTextColor(guiColor(colors.primary));
        renderer->setDefaultTextColor(guiColor(colors.muted));
        renderer->setBorderColor(guiColor(colors.border));
        renderer->setBorderColorFocused(guiColor(colors.accent));
    }
}

void refreshElements()
{
    for (auto& element : elements)
    {
        const std::string& text = persianLanguage ? element.persian : element.english;
        const float y = element.y;
        if (element.label)
        {
            element.textSprite.reset();
            element.textTexture.reset();
#ifdef _WIN32
            element.label->setText("");
            updateTextOverlay(element, text, colorFor(element.tone));
#else
            element.label->setText(text);
            element.label->setPosition({outputScale(element.x), outputScale(y)});
            element.label->setTextSize(static_cast<unsigned int>(
                std::max(1l, std::lround(element.textSize * uiScale))));
            element.label->setHorizontalAlignment(persianLanguage ? tgui::HorizontalAlignment::Right
                                                                  : tgui::HorizontalAlignment::Left);
#endif
            element.label->getRenderer()->setTextColor(guiColor(colorFor(element.tone)));
        }
        else
        {
            element.textSprite.reset();
            element.textTexture.reset();
#ifdef _WIN32
            element.button->setText("");
#else
            element.button->setText(text);
#endif
            element.button->setPosition({outputScale(mirroredX(element.x, element.width)), outputScale(y)});
            element.button->setSize({outputScale(element.width), outputScale(element.height)});
            element.button->setTextSize(static_cast<unsigned int>(
                std::max(1l, std::lround(element.textSize * uiScale))));
            auto* renderer = element.button->getRenderer();
            const Palette& colors = palette();
            if (element.buttonRole == ButtonRole::Primary)
            {
                renderer->setBackgroundColor(guiColor(colors.accent));
                renderer->setBackgroundColorHover(guiColor(colors.accent));
                renderer->setTextColor(guiColor(colors.inverse));
                renderer->setTextColorHover(guiColor(colors.inverse));
            }
            else if (element.buttonRole == ButtonRole::Navigation)
            {
                const bool active = element.navigationIndex == selectedNavigation;
                renderer->setBackgroundColor(guiColor(active ? colors.accent : colors.sidebar));
                renderer->setBackgroundColorHover(guiColor(active ? colors.accent : colors.raised));
                renderer->setTextColor(guiColor(active ? colors.inverse : colors.secondary));
                renderer->setTextColorHover(guiColor(active ? colors.inverse : colors.primary));
            }
            else if (element.buttonRole == ButtonRole::Choice)
            {
                const int selectedValue = element.choiceGroup == ChoiceGroup::Theme
                                              ? (darkMode ? 1 : 0)
                                              : element.choiceGroup == ChoiceGroup::Language
                                                    ? (persianLanguage ? 1 : 0)
                                                    : (borderlessFullscreen ? 1 : 0);
                const bool active = element.choiceValue == selectedValue;
                renderer->setBackgroundColor(guiColor(active ? colors.accent : colors.raised));
                renderer->setBackgroundColorHover(guiColor(colors.accent));
                renderer->setTextColor(guiColor(active ? colors.inverse : colors.primary));
                renderer->setTextColorHover(guiColor(colors.inverse));
            }
            else
            {
                renderer->setBackgroundColor(guiColor(colors.raised));
                renderer->setBackgroundColorHover(guiColor(colors.border));
                renderer->setTextColor(guiColor(colors.primary));
                renderer->setTextColorHover(guiColor(colors.primary));
            }
            renderer->setBorderColor(guiColor(colors.border));
#ifdef _WIN32
            updateTextOverlay(element, text, buttonTextColor(element));
#endif
        }
    }
    refreshDiagramAnnotations();
    refreshCuttingInputs();
    updateCuttingPageControls();
}

std::optional<double> parseMeasurementText(const std::string& text)
{
    std::string normalized;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        const auto first = static_cast<unsigned char>(text[i]);
        const auto second = i + 1 < text.size()
                                ? static_cast<unsigned char>(text[i + 1])
                                : static_cast<unsigned char>(0);
        if (first == 0xDB && second >= 0xB0 && second <= 0xB9)
        {
            normalized += static_cast<char>('0' + second - 0xB0);
            ++i;
        }
        else if (first == 0xD9 && second >= 0xA0 && second <= 0xA9)
        {
            normalized += static_cast<char>('0' + second - 0xA0);
            ++i;
        }
        else if (first == 0xD9 && second == 0xAB)
        {
            normalized += '.';
            ++i;
        }
        else
            normalized += text[i] == ',' ? '.' : text[i];
    }

    const std::size_t first = normalized.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return std::nullopt;
    const std::size_t last = normalized.find_last_not_of(" \t\r\n");
    normalized = normalized.substr(first, last - first + 1);

    char* end = nullptr;
    const double value = std::strtod(normalized.c_str(), &end);
    if (end == normalized.c_str() || !end || *end != '\0' || !std::isfinite(value))
        return std::nullopt;
    return value;
}

std::optional<double> parseMeasurement(const CuttingInput& input)
{
    if (!input.widget)
        return std::nullopt;
    return parseMeasurementText(input.widget->getText().toStdString());
}

std::optional<std::vector<double>> parseMeasurementList(const CuttingInput& input)
{
    if (!input.widget)
        return std::nullopt;

    const std::string text = input.widget->getText().toStdString();
    std::vector<double> values;
    std::string token;
    const auto appendToken = [&]() -> bool
    {
        const auto value = parseMeasurementText(token);
        if (!value || *value <= 0.0)
            return false;
        values.push_back(*value);
        token.clear();
        return true;
    };

    for (std::size_t i = 0; i < text.size(); ++i)
    {
        const auto first = static_cast<unsigned char>(text[i]);
        const auto second = i + 1 < text.size()
                                ? static_cast<unsigned char>(text[i + 1])
                                : static_cast<unsigned char>(0);
        if (text[i] == ';' || (first == 0xD8 && second == 0x9B))
        {
            if (!appendToken())
                return std::nullopt;
            if (text[i] != ';')
                ++i;
        }
        else
            token += text[i];
    }

    if (!appendToken())
        return std::nullopt;
    return values;
}

std::string formatNumber(double value, int precision)
{
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(precision) << value;
    return stream.str();
}

std::string persianDigits(const std::string& value)
{
    static const std::array<const char*, 10> digits{
        "۰", "۱", "۲", "۳", "۴", "۵", "۶", "۷", "۸", "۹"};
    std::string result;
    for (const char character : value)
    {
        if (character >= '0' && character <= '9')
            result += digits[static_cast<std::size_t>(character - '0')];
        else if (character == '.')
            result += "٫";
        else
            result += character;
    }
    return result;
}

void refreshDiagramAnnotations()
{
    cuttingAnnotations.clear();
#ifdef _WIN32
    if (!cuttingPlan.valid)
        return;

    const auto addAnnotation = [](std::string english, std::string persian,
                                  float centerX, float y, unsigned int textSize,
                                  bool centerVertically, float maxWidth)
    {
        const std::string& text = persianLanguage ? persian : english;
        const float readabilityScale = persianLanguage ? 1.08f : 1.f;
        unsigned int fontSize = static_cast<unsigned int>(
            std::max(1l, std::lround(textSize * uiScale * readabilityScale)));
        sf::Image image = renderTextImage(text, fontSize, true, persianLanguage);
        float imageWidth = static_cast<float>(image.getSize().x) / uiScale;
        while (maxWidth > 0.f && imageWidth > maxWidth && fontSize > 7)
        {
            --fontSize;
            image = renderTextImage(text, fontSize, true, persianLanguage);
            imageWidth = static_cast<float>(image.getSize().x) / uiScale;
        }
        if (maxWidth > 0.f && imageWidth > maxWidth)
            return false;

        cuttingAnnotations.emplace_back();
        auto& annotation = cuttingAnnotations.back();
        annotation.english = std::move(english);
        annotation.persian = std::move(persian);
        annotation.centerX = centerX;
        annotation.y = y;
        annotation.textSize = textSize;
        annotation.textTexture = std::make_unique<sf::Texture>();
        if (!annotation.textTexture->loadFromImage(image))
            throw std::runtime_error("Could not upload a cutting measurement label.");
        annotation.textTexture->setSmooth(false);
        annotation.textSprite = std::make_unique<sf::Sprite>(*annotation.textTexture);

        const float imageHeight = static_cast<float>(image.getSize().y) / uiScale;
        const float textY = centerVertically ? y - imageHeight / 2.f : y;
        annotation.textSprite->setPosition({
            std::round(mirroredX(centerX - imageWidth / 2.f, imageWidth) * uiScale),
            std::round(textY * uiScale)});
        annotation.textSprite->setColor(guiColor(colorFor(Tone::Primary)));
        return true;
    };

    const std::size_t pageStart = cuttingPageStart();
    const std::size_t pageEnd = cuttingPageEnd();
    const std::size_t cutsOnPage = pageEnd - pageStart;
    float startFraction = pageStart == 0
                              ? 0.f
                              : static_cast<float>(cuttingPlan.distancesFromA[pageStart - 1] /
                                                   cuttingPlan.length);
    for (std::size_t i = pageStart; i < pageEnd; ++i)
    {
        const float endFraction = static_cast<float>(
            cuttingPlan.distancesFromA[i] / cuttingPlan.length);
        const float cutX = CuttingDiagramBarX + CuttingDiagramBarWidth * endFraction;
        const float rowFraction = static_cast<float>(i - pageStart + 1) /
                                  static_cast<float>(cutsOnPage + 1);
        const float arrowY = CuttingTopViewY + CuttingTopViewHeight * rowFraction;
        const std::string distance = formatNumber(cuttingPlan.distancesFromA[i], 2);
        addAnnotation(distance + " mm", persianDigits(distance) + " mm",
                      CuttingDiagramBarX - 36.f, arrowY, 12, true, 70.f);

        const float startX = CuttingDiagramBarX + CuttingDiagramBarWidth * startFraction;
        const float segmentCenterX = (startX + cutX) / 2.f;
        const float segmentWidth = cutX - startX;
        const std::string weight = formatNumber(cuttingPlan.sourcePieceWeights[i], 2);
        if (segmentWidth > 10.f)
        {
            addAnnotation(weight + " g", persianDigits(weight) + " g",
                          segmentCenterX, CuttingProfileBottom - 26.f, 12, false,
                          segmentWidth - 8.f);
        }
        startFraction = endFraction;
    }
#endif
}

void setCuttingResult(std::string english, std::string persian, Tone tone)
{
    auto& result = elements[cuttingResultElement];
    result.english = std::move(english);
    result.persian = std::move(persian);
    result.tone = tone;
}

void refreshCuttingResultPage()
{
    const std::size_t start = cuttingPageStart();
    const std::size_t end = cuttingPageEnd();
    const std::size_t total = cuttingPlan.distancesFromA.size();
    std::string english = "Cuts " + std::to_string(start + 1) + "-" +
                          std::to_string(end) + " of " + std::to_string(total);
    std::string persian = "برش " + persianDigits(std::to_string(start + 1)) + " تا " +
                          persianDigits(std::to_string(end)) + " از " +
                          persianDigits(std::to_string(total));

    for (std::size_t i = start; i < end; ++i)
    {
        const double distanceFromA = cuttingPlan.distancesFromA[i];
        const double distanceFromB = cuttingPlan.length - distanceFromA;
        const std::string index = std::to_string(i + 1);
        const std::string targetWeight = formatNumber(cuttingPlan.targetWeightsAt750[i], 2);
        const std::string sourceWeight = formatNumber(cuttingPlan.sourcePieceWeights[i], 2);
        const std::string purity = std::to_string(static_cast<int>(cuttingPlan.purity));
        const std::string fromAMm = formatNumber(distanceFromA, 2);
        const std::string fromBMm = formatNumber(distanceFromB, 2);
        english += "\nCut " + index + " — target " + targetWeight + " g @750; take " +
                   sourceWeight + " g from @" + purity + "\nA: " + fromAMm +
                   " mm | B: " + fromBMm + " mm";
        persian += "\nبرش " + persianDigits(index) + " — هدف " +
                   persianDigits(targetWeight) + " g @750؛ برش " +
                   persianDigits(sourceWeight) + " g از شمش با عیار " +
                   persianDigits(purity) + "\nA: " + persianDigits(fromAMm) +
                   " mm | B: " +
                   persianDigits(fromBMm) + " mm";
        if (i + 1 < end)
        {
            english += "\n--------------------";
            persian += "\n--------------------";
        }
    }

    setCuttingResult(std::move(english), std::move(persian), Tone::Primary);
    cuttingOutputActive = true;
}

void changeCuttingPage(int direction)
{
    if (!cuttingPlan.valid)
        return;

    const std::size_t pageCount = cuttingPageCount();
    if (direction < 0 && cuttingPageIndex > 0)
        --cuttingPageIndex;
    else if (direction > 0 && cuttingPageIndex + 1 < pageCount)
        ++cuttingPageIndex;
    else
        return;

    refreshCuttingResultPage();
    refreshElements();
}

void invalidateCuttingPlan()
{
    cuttingPlan.valid = false;
    cuttingPageIndex = 0;
    if (cuttingOutputActive)
    {
        setCuttingResult("Add target weights, then calculate.",
                         "وزن قطعه‌ها را وارد و محاسبه کنید.", Tone::Muted);
        cuttingOutputActive = false;
        refreshElements();
    }
}

void appendDesiredBar()
{
    auto& input = cuttingInputs[static_cast<std::size_t>(CuttingMeasurement::RequestedWeights)];
    std::string text = input.widget->getText().toStdString();
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    if (last == std::string::npos)
        return;
    text.resize(last + 1);
    const bool endsWithArabicSemicolon =
        text.size() >= 2 && static_cast<unsigned char>(text[text.size() - 2]) == 0xD8 &&
        static_cast<unsigned char>(text.back()) == 0x9B;
    if (text.back() != ';' && !endsWithArabicSemicolon)
        text += "; ";
    input.widget->setText(text);
    input.widget->setCaretPosition(input.widget->getText().length());
    input.widget->setFocused(true);
}

void showCuttingError(std::string english, std::string persian)
{
    cuttingPlan.valid = false;
    cuttingPageIndex = 0;
    setCuttingResult(std::move(english), std::move(persian), Tone::Negative);
    cuttingOutputActive = true;
    refreshElements();
}

void calculateCuttingPlan()
{
    std::array<double, CuttingInputCount> measurements{};
    std::vector<double> requestedWeights;
    for (std::size_t i = 0; i < cuttingInputs.size(); ++i)
    {
        if (i == static_cast<std::size_t>(CuttingMeasurement::RequestedWeights))
        {
            const auto values = parseMeasurementList(cuttingInputs[i]);
            if (!values)
            {
                showCuttingError("Check every measurement and desired bar weight.",
                                 "اندازه‌ها و وزن همهٔ قطعه‌های درخواستی را بررسی کنید.");
                return;
            }
            requestedWeights = *values;
            continue;
        }

        const auto value = parseMeasurement(cuttingInputs[i]);
        if (!value || *value <= 0.0)
        {
            showCuttingError("Check every measurement and desired bar weight.",
                             "اندازه‌ها و وزن همهٔ قطعه‌های درخواستی را بررسی کنید.");
            return;
        }
        measurements[i] = *value;
    }

    const double totalWeight = measurements[static_cast<std::size_t>(CuttingMeasurement::TotalWeight)];
    const double length = measurements[static_cast<std::size_t>(CuttingMeasurement::Length)];
    const double heightAtA = measurements[static_cast<std::size_t>(CuttingMeasurement::HeightAtEndA)];
    const double heightAtB = measurements[static_cast<std::size_t>(CuttingMeasurement::HeightAtEndB)];
    const double purity = measurements[static_cast<std::size_t>(CuttingMeasurement::Purity)];
    if (purity < 1.0 || purity > 999.0 || std::floor(purity) != purity)
    {
        showCuttingError("Purity must be a whole number from 1 to 999.",
                         "عیار باید عدد صحیحی بین ۱ تا ۹۹۹ باشد.");
        return;
    }

    std::vector<double> sourcePieceWeights;
    sourcePieceWeights.reserve(requestedWeights.size());
    double sourceWeightTotal = 0.0;
    for (const double weight : requestedWeights)
    {
        const double sourceWeight = weight * (750.0 / purity);
        if (!std::isfinite(sourceWeight) || sourceWeight <= 0.0)
        {
            showCuttingError("Converted source weights are too large or small to calculate reliably.",
                             "وزن تبدیل‌شده برای محاسبه بیش از حد بزرگ یا کوچک است.");
            return;
        }
        sourceWeightTotal += sourceWeight;
        if (!std::isfinite(sourceWeightTotal))
        {
            showCuttingError("Converted source weights are too large to calculate reliably.",
                             "مجموع وزن تبدیل‌شده برای محاسبه بیش از حد بزرگ است.");
            return;
        }
        sourcePieceWeights.push_back(sourceWeight);
    }

    if (sourceWeightTotal >= totalWeight)
    {
        showCuttingError("The source weight needed for the requested 750 targets exceeds the bar or leaves no remainder.",
                         "وزن شمش لازم برای قطعه‌های درخواستی با عیار ۷۵۰ از وزن کل بیشتر است یا باقی‌مانده‌ای نمی‌گذارد.");
        return;
    }

    const double totalHeightArea = length * (heightAtA + heightAtB) / 2.0;
    if (!std::isfinite(totalHeightArea) || totalHeightArea <= 0.0)
    {
        showCuttingError("Measurements are too large to calculate reliably.",
                         "اندازه‌ها برای محاسبه بیش از حد بزرگ هستند.");
        return;
    }

    const auto distanceForWeight = [&](double cumulativeWeight)
    {
        const double targetFraction = cumulativeWeight / totalWeight;
        double low = 0.0;
        double high = length;
        for (int iteration = 0; iteration < 64; ++iteration)
        {
            const double distance = (low + high) / 2.0;
            const double areaToCut = heightAtA * distance +
                                     (heightAtB - heightAtA) * distance * distance / (2.0 * length);
            if (areaToCut / totalHeightArea < targetFraction)
                low = distance;
            else
                high = distance;
        }
        return (low + high) / 2.0;
    };

    std::vector<double> distancesFromA;
    distancesFromA.reserve(requestedWeights.size());
    double cumulativeWeight = 0.0;
    for (const double weight : sourcePieceWeights)
    {
        cumulativeWeight += weight;
        distancesFromA.push_back(distanceForWeight(cumulativeWeight));
    }

    cuttingPlan = {true, length, heightAtA, heightAtB, purity,
                   requestedWeights, sourcePieceWeights, distancesFromA};
    cuttingPageIndex = 0;
    refreshCuttingResultPage();
    refreshElements();
}

void setWidgetsVisible(const std::vector<tgui::Widget::Ptr>& widgets, bool visible)
{
    for (const auto& widget : widgets)
        widget->setVisible(visible);
}

void drawDashboard(sf::RenderWindow& window)
{
    const Palette& colors = palette();
    drawRect(window, 0.f, 0.f, 244.f, static_cast<float>(WindowHeight), colors.sidebar);
    drawLine(window, {243.f, 0.f}, {243.f, static_cast<float>(WindowHeight)}, colors.border);

    sf::CircleShape logo(outputScale(17.f));
    logo.setPosition({outputScale(mirroredX(27.f, 34.f)), outputScale(28.f)});
    logo.setFillColor(colors.accent);
    window.draw(logo);

    drawLine(window, {10.f, 480.f}, {234.f, 480.f}, colors.border);

    for (float x : {274.f, 544.f, 814.f, 1084.f})
    {
        drawRect(window, x, 178.f, 250.f, 122.f, colors.surface, colors.border);
        drawRect(window, x + 17.f, 195.f, 30.f, 30.f, colors.raised);
    }
    drawRect(window, 274.f, 320.f, 688.f, 545.f, colors.surface, colors.border);
    drawRect(window, 982.f, 320.f, 418.f, 545.f, colors.surface, colors.border);
}

void drawSettings(sf::RenderWindow& window)
{
    const Palette& colors = palette();
    drawRect(window, 274.f, 150.f, 1126.f, 715.f, colors.surface, colors.border);
    drawRect(window, 300.f, 238.f, 510.f, 225.f, colors.raised, colors.border);
    drawRect(window, 832.f, 238.f, 542.f, 225.f, colors.raised, colors.border);
    drawRect(window, 300.f, 487.f, 1074.f, 125.f, colors.raised, colors.border);
}

void drawPlaceholderSection(sf::RenderWindow& window)
{
    const Palette& colors = palette();
    drawRect(window, 274.f, 150.f, 1126.f, 715.f, colors.surface, colors.border);
}

void drawCuttingFeature(sf::RenderWindow& window)
{
    const Palette& colors = palette();
    drawRect(window, 274.f, 150.f, 1126.f, 715.f, colors.surface, colors.border);
    drawRect(window, 300.f, 230.f, 1074.f, 250.f, colors.raised, colors.border);
    drawRect(window, 300.f, 500.f, 1074.f, 340.f, colors.raised, colors.border);

    const float barX = CuttingDiagramBarX;
    const float barWidth = CuttingDiagramBarWidth;
    const float topY = CuttingTopViewY;
    const float topHeight = CuttingTopViewHeight;
    const std::size_t pageStart = cuttingPageStart();
    const std::size_t pageEnd = cuttingPageEnd();
    const std::size_t cutsOnPage = pageEnd - pageStart;
    const sf::Color gold = darkMode ? sf::Color{147, 108, 38} : sf::Color{187, 142, 59};
    const sf::Color pieceGold = darkMode ? sf::Color{205, 161, 73} : sf::Color{225, 190, 113};
    const sf::Color cutColor = darkMode ? sf::Color{255, 104, 91} : sf::Color{184, 45, 45};

    drawRect(window, barX, topY, barWidth, topHeight, gold, colors.primary);
    if (cuttingPlan.valid)
    {
        float startFraction = 0.f;
        for (const double distance : cuttingPlan.distancesFromA)
        {
            const float endFraction = static_cast<float>(distance / cuttingPlan.length);
            const float startX = barX + barWidth * startFraction;
            const float endX = barX + barWidth * endFraction;
            if (endX - startX > 2.f)
                drawRect(window, startX + 1.f, topY + 1.f, endX - startX - 1.f,
                         topHeight - 2.f, pieceGold);
            startFraction = endFraction;
        }
        for (std::size_t i = pageStart; i < pageEnd; ++i)
        {
            const float fraction = static_cast<float>(
                cuttingPlan.distancesFromA[i] / cuttingPlan.length);
            const float cutX = barX + barWidth * fraction;
            const float rowFraction = static_cast<float>(i - pageStart + 1) /
                                      static_cast<float>(cutsOnPage + 1);
            const float arrowY = topY + topHeight * rowFraction;
            drawDimensionArrow(window, barX + 2.f, cutX, arrowY, colors.primary);
        }
        drawRect(window, barX, topY, barWidth, topHeight, sf::Color::Transparent, colors.primary);
        for (std::size_t i = 0; i < cuttingPlan.distancesFromA.size(); ++i)
        {
            const float cutX = barX + barWidth * static_cast<float>(
                cuttingPlan.distancesFromA[i] / cuttingPlan.length);
            const bool activeCut = i >= pageStart && i < pageEnd;
            drawLine(window, {cutX, topY - 6.f}, {cutX, topY + topHeight + 6.f},
                     activeCut ? cutColor : colors.border, activeCut ? 3.f : 1.f);
        }
    }

    const float profileBottom = CuttingProfileBottom;
    const float profileHeight = CuttingProfileHeight;
    const double heightAtA = cuttingPlan.valid ? cuttingPlan.heightAtA : 1.0;
    const double heightAtB = cuttingPlan.valid ? cuttingPlan.heightAtB : 1.0;
    const double maximumHeight = std::max(heightAtA, heightAtB);
    const float topAtA = profileBottom - profileHeight * static_cast<float>(heightAtA / maximumHeight);
    const float topAtB = profileBottom - profileHeight * static_cast<float>(heightAtB / maximumHeight);
    const std::vector<sf::Vector2f> profile{
        {barX, profileBottom}, {barX, topAtA},
        {barX + barWidth, topAtB}, {barX + barWidth, profileBottom}};
    drawPolygon(window, profile, gold);
    if (cuttingPlan.valid)
    {
        float startFraction = 0.f;
        for (const double distance : cuttingPlan.distancesFromA)
        {
            const float endFraction = static_cast<float>(distance / cuttingPlan.length);
            const float startX = barX + barWidth * startFraction;
            const float endX = barX + barWidth * endFraction;
            const float topAtStart = topAtA + (topAtB - topAtA) * startFraction;
            const float topAtEnd = topAtA + (topAtB - topAtA) * endFraction;
            if (endX - startX > 2.f)
            {
                const std::vector<sf::Vector2f> pieceProfile{
                    {startX + 1.f, profileBottom - 1.f}, {startX + 1.f, topAtStart + 1.f},
                    {endX, topAtEnd + 1.f}, {endX, profileBottom - 1.f}};
                drawPolygon(window, pieceProfile, pieceGold);
            }
            startFraction = endFraction;
        }
    }
    drawPolygon(window, profile, sf::Color::Transparent, colors.primary);
    if (cuttingPlan.valid)
    {
        for (std::size_t i = 0; i < cuttingPlan.distancesFromA.size(); ++i)
        {
            const double distance = cuttingPlan.distancesFromA[i];
            const float fraction = static_cast<float>(distance / cuttingPlan.length);
            const float cutX = barX + barWidth * fraction;
            const float topAtCut = topAtA + (topAtB - topAtA) * fraction;
            const bool activeCut = i >= pageStart && i < pageEnd;
            drawLine(window, {cutX, topAtCut - 3.f}, {cutX, profileBottom + 2.f},
                     activeCut ? cutColor : colors.border, activeCut ? 3.f : 1.f);
        }
    }

    drawRect(window, 380.f, CuttingLegendY + 0.5f, 14.f, 12.f, pieceGold, colors.border);
    const auto& cutLegend = elements[cuttingCutLegendElement];
    const float cutLegendWidth = cutLegend.textTexture
                                    ? static_cast<float>(cutLegend.textTexture->getSize().x) / uiScale
                                    : cutLegend.label->getSize().x / uiScale;
    const float cutLineX = cutLegend.x + cutLegendWidth + 8.f;
    drawLine(window, {cutLineX, CuttingLegendY + 6.5f},
             {cutLineX + 30.f, CuttingLegendY + 6.5f}, cutColor, 3.f);
}

void drawTextOverlays(sf::RenderWindow& window)
{
#ifdef _WIN32
    for (const auto& element : elements)
    {
        const bool visible = element.label ? element.label->isVisible() : element.button->isVisible();
        if (visible && element.textSprite)
            window.draw(*element.textSprite);
    }
    if (cuttingFeatureVisible)
    {
        for (const auto& annotation : cuttingAnnotations)
        {
            if (annotation.textSprite)
                window.draw(*annotation.textSprite);
        }
    }
#else
    (void)window;
#endif
}

void configureViewport(sf::RenderWindow& window, tgui::Gui& gui)
{
    const sf::Vector2u windowSize = window.getSize();
    if (windowSize.x == 0 || windowSize.y == 0)
        return;

    uiScale = std::min(static_cast<float>(windowSize.x) / static_cast<float>(WindowWidth),
                       static_cast<float>(windowSize.y) / static_cast<float>(WindowHeight));
    canvasWidth = static_cast<float>(windowSize.x) / uiScale;
    canvasHeight = static_cast<float>(windowSize.y) / uiScale;

    const float pixelWidth = static_cast<float>(windowSize.x);
    const float pixelHeight = static_cast<float>(windowSize.y);
    sf::View view(sf::FloatRect({0.f, 0.f}, {pixelWidth, pixelHeight}));
    window.setView(view);
    gui.setAbsoluteViewport({0.f, 0.f, pixelWidth, pixelHeight});
    gui.setAbsoluteView({0.f, 0.f, pixelWidth, pixelHeight});
    gui.setTextSize(static_cast<unsigned int>(std::max(1l, std::lround(14.f * uiScale))));
}

#ifdef _WIN32
class SingleInstance
{
public:
    ~SingleInstance()
    {
        if (mutex)
            CloseHandle(mutex);
    }

    bool acquire()
    {
        mutex = CreateMutexW(nullptr, TRUE, L"Local\\GOMA-Single-Instance");
        if (!mutex)
        {
            MessageBoxW(nullptr, L"GOMA could not check whether another instance is running.",
                        L"GOMA", MB_OK | MB_ICONERROR);
            return false;
        }

        if (GetLastError() != ERROR_ALREADY_EXISTS)
            return true;

        CloseHandle(mutex);
        mutex = nullptr;

        HWND existingWindow = nullptr;
        for (int attempt = 0; attempt < 20 && !existingWindow; ++attempt)
        {
            existingWindow = FindWindowW(nullptr, L"GOMA");
            if (!existingWindow)
                Sleep(50);
        }

        if (existingWindow)
        {
            if (IsIconic(existingWindow))
                ShowWindow(existingWindow, SW_RESTORE);
            BringWindowToTop(existingWindow);
            if (!SetForegroundWindow(existingWindow))
                FlashWindow(existingWindow, TRUE);
        }
        else
        {
            MessageBoxW(nullptr, L"GOMA is already starting. Please try again in a moment.",
                        L"GOMA", MB_OK | MB_ICONINFORMATION);
        }
        return false;
    }

private:
    HANDLE mutex{};
};
#endif

void setWindowMode(sf::RenderWindow& window, tgui::Gui& gui, bool fullscreen)
{
    if (borderlessFullscreen == fullscreen)
        return;

    borderlessFullscreen = fullscreen;
    window.close();
    constexpr const char* title = "GOMA";
    if (fullscreen)
        window.create(sf::VideoMode::getDesktopMode(), title, sf::Style::None);
    else
        window.create(sf::VideoMode({WindowWidth, WindowHeight}), title, sf::Style::Default);

    if (!window.isOpen())
        throw std::runtime_error("Could not change the Goma window mode.");

    window.setFramerateLimit(60);
    gui.setWindow(window);
    configureViewport(window, gui);
    saveSettings();
}

void setCurrentSection(bool showSettings, bool showCuttingFeature, bool showPlaceholder,
                       std::string placeholderTitleEnglish, std::string placeholderTitlePersian)
{
    settingsVisible = showSettings;
    cuttingFeatureVisible = showCuttingFeature;
    placeholderSectionVisible = showPlaceholder;
    setWidgetsVisible(dashboardWidgets, !showSettings && !showCuttingFeature && !showPlaceholder);
    setWidgetsVisible(settingsWidgets, showSettings);
    setWidgetsVisible(cuttingWidgets, showCuttingFeature);
    setWidgetsVisible(placeholderWidgets, showPlaceholder);
    if (showPlaceholder)
    {
        elements[placeholderTitleElement].english = std::move(placeholderTitleEnglish);
        elements[placeholderTitleElement].persian = std::move(placeholderTitlePersian);
    }
    updateHeader();
}
} // namespace

int main()
{
#ifdef _WIN32
    SingleInstance singleInstance;
    if (!singleInstance.acquire())
        return 0;
#endif

    loadSettings();

    sf::RenderWindow window;
    if (borderlessFullscreen)
        window.create(sf::VideoMode::getDesktopMode(), "GOMA", sf::Style::None);
    else
        window.create(sf::VideoMode({WindowWidth, WindowHeight}), "GOMA", sf::Style::Default);
    if (!window.isOpen())
        throw std::runtime_error("Could not create the GOMA window.");
    window.setFramerateLimit(60);
    tgui::Gui gui(window);
    gui.setTextSize(14);
    configureViewport(window, gui);

    currentWidgets = &sidebarWidgets;
    addLabel(gui, "G", "گ", 37.f, 33.f, 17, Tone::Primary, true);
    addLabel(gui, "GOMA", "گوما", 72.f, 27.f, 19, Tone::Primary, true);
    addLabel(gui, "GOLD DESK", "میز طلا", 73.f, 50.f, 10, Tone::Muted, true);
    addLabel(gui, "MENU", "فهرست", 27.f, 111.f, 10, Tone::Muted, true);

    const std::array<std::pair<std::string, std::string>, 7> navigation{{
        {"Overview", "نمای کلی"}, {"Register Document", "ثبت سند"},
        {"Transactions", "تراکنش‌ها"}, {"Inventory", "موجودی"},
        {"Reports", "گزارش‌ها"}, {"Melted Gold Bar Cutting", "قیچی شمش ابشده"},
        {"Settings", "تنظیمات"}}};

    currentWidgets = &dashboardWidgets;
    pageTitleElement = elements.size();
    addLabel(gui, "Overview", "نمای کلی", 274.f, 42.f, 25, Tone::Primary, true);
    pageSubtitleElement = elements.size();
    addLabel(gui, "A clear view of your store activity.", "نمایی از فعالیت فروشگاه شما.",
             275.f, 78.f, 13, Tone::Muted);

    struct Metric
    {
        const char* titleEn;
        const char* titleFa;
        const char* icon;
    };
    const std::array<Metric, 4> metrics{{
        {"SALES TODAY", "فروش امروز", "↗"},
        {"PURCHASES TODAY", "خرید امروز", "↙"},
        {"ITEMS SOLD", "تعداد فروش", "#"},
        {"GOLD PRICE / G", "قیمت هر گرم طلا", "Au"},
    }};
    for (std::size_t i = 0; i < metrics.size(); ++i)
    {
        const float x = 274.f + static_cast<float>(i) * 270.f;
        const auto& metric = metrics[i];
        addLabel(gui, metric.titleEn, metric.titleFa, x + 57.f, 201.f, 13, Tone::Secondary);
        addLabel(gui, "—", "—", x + 18.f, 239.f, 24, Tone::Primary, true);
        const bool goldPrice = i == metrics.size() - 1;
        addLabel(gui, goldPrice ? "No rate set" : "No records yet",
                 goldPrice ? "نرخی ثبت نشده" : "هنوز موردی ثبت نشده",
                 x + 18.f, 274.f, 12, Tone::Muted);
        addLabel(gui, metric.icon, metric.icon, x + 25.f, 199.f, 15, Tone::Accent, true);
    }

    addLabel(gui, "Sales overview", "مرور فروش", 298.f, 343.f, 16, Tone::Primary, true);
    addLabel(gui, "Sales trends will appear after entries are added.",
             "روند فروش پس از ثبت اطلاعات نمایش داده می‌شود.",
             298.f, 369.f, 11, Tone::Muted);

    addLabel(gui, "Recent activity", "فعالیت‌های اخیر", 1000.f, 343.f, 16, Tone::Primary, true);
    addLabel(gui, "No transactions recorded yet.", "هنوز تراکنشی ثبت نشده است.",
             1000.f, 369.f, 11, Tone::Muted);
    addLabel(gui, "Entries will appear here when available.",
             "پس از ثبت، اطلاعات در این بخش نمایش داده می‌شود.",
             1000.f, 500.f, 12, Tone::Muted);

    currentWidgets = &placeholderWidgets;
    placeholderTitleElement = elements.size();
    addLabel(gui, "Register Document", "ثبت سند", 326.f, 180.f, 22, Tone::Primary, true);

    currentWidgets = &settingsWidgets;
    addLabel(gui, "Settings", "تنظیمات", 326.f, 180.f, 22, Tone::Primary, true);
    addLabel(gui, "Appearance", "ظاهر برنامه", 326.f, 270.f, 18, Tone::Primary, true);
    addLabel(gui, "Choose a color theme", "پوسته رنگی را انتخاب کنید", 326.f, 302.f, 12, Tone::Muted);
    auto brightButton = addButton(gui, "Bright", "روشن", 326.f, 355.f, 150.f, 42.f,
                                  ButtonRole::Choice, ChoiceGroup::Theme, 0);
    auto darkButton = addButton(gui, "Dark", "تیره", 490.f, 355.f, 150.f, 42.f,
                                ButtonRole::Choice, ChoiceGroup::Theme, 1);
    brightButton->onPress([] { darkMode = false; saveSettings(); refreshElements(); });
    darkButton->onPress([] { darkMode = true; saveSettings(); refreshElements(); });

    addLabel(gui, "Language", "زبان برنامه", 858.f, 270.f, 18, Tone::Primary, true);
    addLabel(gui, "Choose the language used in the app", "زبان مورد استفاده در برنامه را انتخاب کنید",
             858.f, 302.f, 12, Tone::Muted);
    auto persianButton = addButton(gui, "Persian (فارسی)", "فارسی", 858.f, 355.f, 174.f, 42.f,
                                   ButtonRole::Choice, ChoiceGroup::Language, 1);
    auto englishButton = addButton(gui, "English", "English", 1046.f, 355.f, 174.f, 42.f,
                                   ButtonRole::Choice, ChoiceGroup::Language, 0);
    persianButton->onPress([]
    {
        persianLanguage = true;
        saveSettings();
        refreshElements();
    });
    englishButton->onPress([]
    {
        persianLanguage = false;
        saveSettings();
        refreshElements();
    });

    addLabel(gui, "Display mode", "حالت نمایش", 326.f, 505.f, 16, Tone::Primary, true);
    addLabel(gui, "Use your desktop resolution without window borders.",
             "استفاده از وضوح نمایشگر بدون حاشیه پنجره.", 326.f, 536.f, 12, Tone::Muted);
    auto windowedButton = addButton(gui, "Windowed", "پنجره‌ای", 850.f, 520.f, 176.f, 42.f,
                                    ButtonRole::Choice, ChoiceGroup::Display, 0);
    auto fullscreenButton = addButton(gui, "Borderless fullscreen", "تمام‌صفحه بدون حاشیه",
                                      1040.f, 520.f, 300.f, 42.f,
                                      ButtonRole::Choice, ChoiceGroup::Display, 1);
    windowedButton->onPress([&window, &gui]
    {
        setWindowMode(window, gui, false);
        refreshElements();
    });
    fullscreenButton->onPress([&window, &gui]
    {
        setWindowMode(window, gui, true);
        refreshElements();
    });
    addLabel(gui, "F11 toggles borderless fullscreen. Escape returns to windowed mode.",
             "کلید F11 برای تمام‌صفحه؛ Escape برای بازگشت به حالت پنجره‌ای.",
             326.f, 575.f, 11, Tone::Muted);

    currentWidgets = &cuttingWidgets;
    addLabel(gui, "Melted Gold Bar Cutting", "قیچی شمش ابشده",
             326.f, 180.f, 22, Tone::Primary, true);
    addLabel(gui, "Straight cut across the width, perpendicular to the bar's length.",
             "برش مستقیم در سراسر عرض شمش و عمود بر طول آن.",
             326.f, 212.f, 12, Tone::Muted);

    const std::array<std::pair<std::string, std::string>, CuttingInputCount> cuttingFieldLabels{{
        {"Total bar weight (g)", "وزن کل شمش (گرم)"},
        {"Desired weight at 750 (g)", "وزن هدف در عیار ۷۵۰ (g)"},
        {"Bar length (mm)", "طول شمش (mm)"},
        {"Height at End A (mm)", "ارتفاع انتهای A (mm)"},
        {"Height at End B (mm)", "ارتفاع انتهای B (mm)"},
        {"Bar purity (1-999)", "عیار شمش (۱ تا ۹۹۹)"},
    }};
    const std::array<float, 3> inputColumns{326.f, 674.f, 1022.f};
    for (std::size_t i = 0; i < cuttingFieldLabels.size(); ++i)
    {
        const bool purityField = i == static_cast<std::size_t>(CuttingMeasurement::Purity);
        const float x = purityField ? inputColumns[2] : inputColumns[i % inputColumns.size()];
        const float labelY = i < 3 ? 248.f : 334.f;
        const float inputY = i < 3 ? 272.f : 358.f;
        addLabel(gui, cuttingFieldLabels[i].first, cuttingFieldLabels[i].second,
                 x, labelY, 12, Tone::Secondary);

        auto input = tgui::EditBox::create();
        input->setTextSize(14);
        input->setAlignment(tgui::HorizontalAlignment::Left);
        if (purityField)
        {
            input->setMaximumCharacters(3);
            input->setText("750");
        }
        gui.add(input);
        const float inputWidth =
            i == static_cast<std::size_t>(CuttingMeasurement::RequestedWeights) || purityField
                ? 180.f
                : 300.f;
        cuttingInputs[i] = {input, x, inputY, inputWidth, 40.f};
        cuttingWidgets.push_back(input);
    }

    auto addBarButton = addButton(gui, "Add another bar", "افزودن قطعهٔ دیگر",
                                  870.f, 272.f, 140.f, 40.f);
    addBarButton->onPress(appendDesiredBar);
    auto calculateButton = addButton(gui, "Calculate cut", "محاسبهٔ برش",
                                     326.f, 424.f, 190.f, 42.f, ButtonRole::Primary);
    calculateButton->onPress(calculateCuttingPlan);

    addLabel(gui, "Top view", "نمای بالا", 326.f, 520.f, 14, Tone::Primary, true);
    addLabel(gui, "End A", "انتهای A", 380.f, 681.f, 10, Tone::Secondary, true);
    addLabel(gui, "End B", "انتهای B", 980.f, 681.f, 10, Tone::Secondary, true);
    addLabel(gui, "Desired pieces", "قطعه‌های درخواستی", 400.f, CuttingLegendY, 10, Tone::Secondary);
    cuttingCutLegendElement = elements.size();
    addLabel(gui, "Cut line", "خط برش", 520.f, CuttingLegendY, 10, Tone::Secondary);
    addLabel(gui, "Side profile — heights at the two ends", "نمای جانبی — ارتفاع دو انتها",
             326.f, 718.f, 12, Tone::Primary, true);

    addLabel(gui, "Cut position", "محل خط برش",
             CuttingResultX, 520.f, 18, Tone::Primary, true);
    cuttingResultElement = elements.size();
    addWrappedLabel(gui, "Add target weights, then calculate.",
                    "وزن قطعه‌ها را وارد و محاسبه کنید.",
                    CuttingResultX, CuttingResultY, CuttingResultWidth, 11, Tone::Muted);
    previousCutPageButton = addButton(gui, "Previous", "قبلی",
                                      CuttingResultX, CuttingPageControlsY, 140.f, 36.f,
                                      ButtonRole::Primary);
    previousCutPageButton->onPress([] { changeCuttingPage(-1); });
    nextCutPageButton = addButton(gui, "Next", "بعدی",
                                  CuttingResultX + 160.f, CuttingPageControlsY, 140.f, 36.f,
                                  ButtonRole::Primary);
    nextCutPageButton->onPress([] { changeCuttingPage(1); });
    addWrappedLabel(gui, "Linear taper; kerf ignored. Weigh pieces after cutting.",
                    "فرض تغییر خطی ارتفاع؛ ضخامت برش نادیده گرفته شده، پس از برش وزن کنید.",
                    CuttingResultX, CuttingAssumptionY, CuttingResultWidth, 10, Tone::Muted);

    for (auto& input : cuttingInputs)
        input.widget->onTextChange([](const tgui::String&) { invalidateCuttingPlan(); });

    currentWidgets = &sidebarWidgets;
    for (std::size_t i = 0; i < navigation.size(); ++i)
    {
        auto button = addButton(gui, navigation[i].first, navigation[i].second,
                                10.f, 138.f + static_cast<float>(i) * 49.f, 224.f, 40.f,
                                ButtonRole::Navigation, ChoiceGroup::None, -1, static_cast<int>(i));
        const bool isSettings = navigation[i].first == "Settings";
        const bool isCuttingFeature = navigation[i].first == "Melted Gold Bar Cutting";
        const bool isPlaceholder = navigation[i].first == "Register Document" ||
                                   navigation[i].first == "Transactions" ||
                                   navigation[i].first == "Inventory" ||
                                   navigation[i].first == "Reports";
        const std::string pageTitleEnglish = navigation[i].first;
        const std::string pageTitlePersian = navigation[i].second;
        button->onPress([i, isSettings, isCuttingFeature, isPlaceholder,
                         pageTitleEnglish, pageTitlePersian]
        {
            selectedNavigation = static_cast<int>(i);
            setCurrentSection(isSettings, isCuttingFeature, isPlaceholder,
                              pageTitleEnglish, pageTitlePersian);
        });
    }
    auto exitButton = addButton(gui, "Exit", "خروج", 10.f, 481.f, 224.f, 40.f,
                                ButtonRole::Navigation);
    exitButton->onPress([&window] { window.close(); });

    setWidgetsVisible(settingsWidgets, false);
    setWidgetsVisible(cuttingWidgets, false);
    setWidgetsVisible(placeholderWidgets, false);
    refreshElements();

    while (window.isOpen())
    {
        while (const std::optional event = window.pollEvent())
        {
            gui.handleEvent(*event);
            if (event->is<sf::Event::Closed>())
                window.close();

            if (event->is<sf::Event::Resized>())
            {
                configureViewport(window, gui);
                refreshElements();
            }

            if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                if (key->code == sf::Keyboard::Key::F11)
                {
                    setWindowMode(window, gui, !borderlessFullscreen);
                    refreshElements();
                }
                else if (key->code == sf::Keyboard::Key::Escape && borderlessFullscreen)
                {
                    setWindowMode(window, gui, false);
                    refreshElements();
                }
            }
        }

        window.clear(palette().background);
        if (settingsVisible)
            drawSettings(window);
        else if (cuttingFeatureVisible)
            drawCuttingFeature(window);
        else if (placeholderSectionVisible)
            drawPlaceholderSection(window);
        else
            drawDashboard(window);
        gui.draw();
        drawTextOverlays(window);
        window.display();
    }

    return 0;
}

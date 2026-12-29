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
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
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
    std::unique_ptr<sf::Texture> textTexture;
    std::unique_ptr<sf::Sprite> textSprite;
};

bool darkMode = false;
bool persianLanguage = true;
bool settingsVisible = false;
bool borderlessFullscreen = false;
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
std::vector<tgui::Widget::Ptr>* currentWidgets = nullptr;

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
                          unsigned int fixedWidth = 0, unsigned int fixedHeight = 0)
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

    RECT measured{0, 0, 0, 0};
    const UINT measureFlags = DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX |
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
    UINT flags = DT_SINGLELINE | DT_NOPREFIX | (rightToLeft ? DT_RTLREADING : 0);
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
    const unsigned int fixedWidth = element.button
                                        ? static_cast<unsigned int>(std::lround(element.width * uiScale))
                                        : 0u;
    const unsigned int fixedHeight = element.button
                                         ? static_cast<unsigned int>(std::lround(element.height * uiScale))
                                         : 0u;
    const sf::Image image = renderTextImage(text, fontSize, element.bold, persianLanguage, fixedWidth, fixedHeight);

    element.textSprite.reset();
    element.textTexture = std::make_unique<sf::Texture>();
    if (!element.textTexture->loadFromImage(image))
        throw std::runtime_error("Could not upload shaped Persian text to an SFML texture.");

    element.textTexture->setSmooth(false);
    element.textSprite = std::make_unique<sf::Sprite>(*element.textTexture);
    const float imageWidth = element.button ? element.width :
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

void refreshElements();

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

    drawLine(window, {10.f, 382.f}, {234.f, 382.f}, colors.border);
    drawRect(window, 27.f, 483.f, 9.f, 9.f, colors.positive);
    drawRect(window, 10.f, 803.f, 224.f, 68.f, colors.surface, colors.border);
    sf::CircleShape avatar(outputScale(15.f));
    avatar.setPosition({outputScale(mirroredX(33.f, 30.f)), outputScale(820.f)});
    avatar.setFillColor(darkMode ? sf::Color{80, 68, 46} : sf::Color{232, 220, 193});
    window.draw(avatar);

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

void drawTextOverlays(sf::RenderWindow& window)
{
#ifdef _WIN32
    for (const auto& element : elements)
    {
        const bool visible = element.label ? element.label->isVisible() : element.button->isVisible();
        if (visible && element.textSprite)
            window.draw(*element.textSprite);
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

void setWindowMode(sf::RenderWindow& window, tgui::Gui& gui, bool fullscreen)
{
    if (borderlessFullscreen == fullscreen)
        return;

    borderlessFullscreen = fullscreen;
    window.close();
    const char* title = persianLanguage ? "گوما | داشبورد فروشگاه طلا" : "Goma | Gold store dashboard";
    if (fullscreen)
        window.create(sf::VideoMode::getDesktopMode(), title, sf::Style::None);
    else
        window.create(sf::VideoMode({WindowWidth, WindowHeight}), title, sf::Style::Default);

    if (!window.isOpen())
        throw std::runtime_error("Could not change the Goma window mode.");

    window.setFramerateLimit(60);
    gui.setWindow(window);
    configureViewport(window, gui);
}

void setCurrentSection(bool showSettings)
{
    settingsVisible = showSettings;
    setWidgetsVisible(dashboardWidgets, !showSettings);
    setWidgetsVisible(settingsWidgets, showSettings);
    updateHeader();
}
} // namespace

int main()
{
    sf::RenderWindow window(sf::VideoMode({WindowWidth, WindowHeight}), "گوما | داشبورد فروشگاه طلا",
                            sf::Style::Default);
    window.setFramerateLimit(60);
    tgui::Gui gui(window);
    gui.setTextSize(14);
    configureViewport(window, gui);

    currentWidgets = &sidebarWidgets;
    addLabel(gui, "G", "گ", 37.f, 33.f, 17, Tone::Primary, true);
    addLabel(gui, "GOMA", "گوما", 72.f, 27.f, 19, Tone::Primary, true);
    addLabel(gui, "GOLD DESK", "میز طلا", 73.f, 50.f, 10, Tone::Muted, true);
    addLabel(gui, "MENU", "فهرست", 27.f, 111.f, 10, Tone::Muted, true);

    const std::array<std::pair<std::string, std::string>, 5> navigation{{
        {"Overview", "نمای کلی"}, {"Transactions", "تراکنش‌ها"}, {"Inventory", "موجودی"},
        {"Reports", "گزارش‌ها"}, {"Settings", "تنظیمات"}}};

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

    currentWidgets = &settingsWidgets;
    addLabel(gui, "Settings", "تنظیمات", 326.f, 180.f, 22, Tone::Primary, true);
    addLabel(gui, "Appearance", "ظاهر برنامه", 326.f, 270.f, 18, Tone::Primary, true);
    addLabel(gui, "Choose a color theme", "پوسته رنگی را انتخاب کنید", 326.f, 302.f, 12, Tone::Muted);
    auto brightButton = addButton(gui, "Bright", "روشن", 326.f, 355.f, 150.f, 42.f,
                                  ButtonRole::Choice, ChoiceGroup::Theme, 0);
    auto darkButton = addButton(gui, "Dark", "تیره", 490.f, 355.f, 150.f, 42.f,
                                ButtonRole::Choice, ChoiceGroup::Theme, 1);
    brightButton->onPress([] { darkMode = false; refreshElements(); });
    darkButton->onPress([] { darkMode = true; refreshElements(); });

    addLabel(gui, "Language", "زبان برنامه", 858.f, 270.f, 18, Tone::Primary, true);
    addLabel(gui, "Choose the language used in the app", "زبان مورد استفاده در برنامه را انتخاب کنید",
             858.f, 302.f, 12, Tone::Muted);
    auto persianButton = addButton(gui, "Persian (فارسی)", "فارسی", 858.f, 355.f, 174.f, 42.f,
                                   ButtonRole::Choice, ChoiceGroup::Language, 1);
    auto englishButton = addButton(gui, "English", "English", 1046.f, 355.f, 174.f, 42.f,
                                   ButtonRole::Choice, ChoiceGroup::Language, 0);
    persianButton->onPress([&window]
    {
        persianLanguage = true;
        window.setTitle("گوما | داشبورد فروشگاه طلا");
        refreshElements();
    });
    englishButton->onPress([&window]
    {
        persianLanguage = false;
        window.setTitle("Goma | Gold store dashboard");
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

    currentWidgets = &sidebarWidgets;
    for (std::size_t i = 0; i < navigation.size(); ++i)
    {
        auto button = addButton(gui, navigation[i].first, navigation[i].second,
                                10.f, 138.f + static_cast<float>(i) * 49.f, 224.f, 40.f,
                                ButtonRole::Navigation, ChoiceGroup::None, -1, static_cast<int>(i));
        button->onPress([i]
        {
            selectedNavigation = static_cast<int>(i);
            setCurrentSection(i == 4);
        });
    }
    auto exitButton = addButton(gui, "Exit", "خروج", 10.f, 383.f, 224.f, 40.f,
                                ButtonRole::Navigation);
    exitButton->onPress([&window] { window.close(); });
    addLabel(gui, "YOUR STORE", "فروشگاه شما", 27.f, 451.f, 10, Tone::Muted, true);
    addLabel(gui, "Open for business", "فروشگاه باز است", 46.f, 477.f, 13, Tone::Secondary);
    addLabel(gui, "S", "س", 43.f, 824.f, 13, Tone::Accent, true);
    addLabel(gui, "Sara's Gold", "طلای سارا", 75.f, 817.f, 13, Tone::Primary, true);
    addLabel(gui, "Store owner", "مدیر فروشگاه", 75.f, 839.f, 11, Tone::Muted);

    setWidgetsVisible(settingsWidgets, false);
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
        drawDashboard(window);
        if (settingsVisible)
            drawSettings(window);
        gui.draw();
        drawTextOverlays(window);
        window.display();
    }

    return 0;
}

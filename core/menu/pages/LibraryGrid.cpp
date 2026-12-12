#include "menu/pages/LibraryGrid.h"

#include "menu/ThumbnailLibrary.h"
#include "menu/pages/AppMenuLayout.h"

#include <algorithm>
#include <cmath>

void DrawColorPackDots(UiRenderer &ui, float x, float y, float w, float h,
                       float diameter, float pitch, float alpha)
{
    // Snap the group once so all three dots have equal pixel diameters,
    // spacing, and vertical centers at every menu scale.
    const float s = ui.GetPixelScale();
    const float dot = std::max(1.0f, std::round(diameter * s));
    const float step = std::max(dot + 1.0f, std::round(pitch * s));
    const float left = std::round((x + w * 0.5f) * s - (dot + step * 2.0f) * 0.5f);
    const float top = std::round((y + h * 0.5f) * s - dot * 0.5f);
    const XrColor4f colors[3] = {{0.95f, 0.3f, 0.3f, alpha},
                                {0.35f, 0.8f, 0.45f, alpha},
                                {0.35f, 0.55f, 1.0f, alpha}};
    for (int i = 0; i < 3; ++i)
        ui.DrawQuadRounded((left + i * step) / s, top / s, dot / s, dot / s,
                           colors[i], dot / (2.0f * s));
}

namespace
{
    // A small, Library-only reduction gives four-column titles more room,
    // without shrinking the already-small score/category badges.
    constexpr float kCardTitleScale = 0.94f;
    constexpr float kGap = 7.0f;            // between cards
    constexpr float kThumbRadius = 5.0f;    // a thumbnail's corners
    constexpr float kLabelHeight = 34.0f;   // preserve the existing row pitch and navigation
    // Six complete rows fit in the 189-unit content viewport. Keep square
    // artwork and readable text, using the full row width for metadata.
    constexpr float kListRowHeight = 28.0f;
    constexpr float kListThumbWidth = 24.0f;
    constexpr float kListTextOffset = 34.0f;
    constexpr float kListMetaWidth = 96.0f;
    constexpr const char *kEllipsis = "\xE2\x80\xA6";

    XrColor4f WithAlpha(XrColor4f c, float alpha)
    {
        c.a *= alpha;
        return c;
    }

    float TextY(UiRenderer &ui, UiFontHandle font, float centerY, float scale = 1.0f)
    {
        return centerY - (ui.GetFontPHeight(font) / 2.0f + ui.GetFontPStart(font)) * scale;
    }

    // Restore the original List view size; square art uses a middle ground.
    constexpr float kPackW = 18.5f, kPackH = 8.0f, kPackCardScale = 0.75f;
    void DrawPackBadge(UiRenderer &ui, float right, float top, float scale, float alpha)
    {
        const float w = kPackW * scale, h = kPackH * scale;
        const float x = right - w;
        ui.DrawQuadRounded(x, top, w, h, WithAlpha({0.07f, 0.075f, 0.105f, 0.85f}, alpha), h / 2.0f);
        DrawColorPackDots(ui, x, top, w, h, 3.8f * scale, 5.2f * scale, alpha);
    }

    // Linear red (0) -> yellow (50) -> green (100) ratings.
    XrColor4f ScoreColor(int score)
    {
        if (score <= 50)
        {
            const float t = std::clamp(score / 50.0f, 0.0f, 1.0f);
            return {0.94f, 0.26f + 0.58f * t, 0.21f, 1.0f};
        }
        const float t = std::clamp((score - 50) / 50.0f, 0.0f, 1.0f);
        return {0.94f - 0.60f * t, 0.84f, 0.21f + 0.14f * t, 1.0f};
    }

    // Smooth star in the normal amber UI style, at the existing size.
    void DrawFavoriteStar(UiRenderer &ui, const UiMenuResources &r, float x, float y, float size, float alpha)
    {
        if (r.icons)
            r.icons->Draw(ui, kIconFavoriteStar, x, y, size, alpha, kMenuSelectionColor);
    }

    // Fit the entire row before drawing; preserve List view sizing.
    float DrawMetadata(UiRenderer &ui, const UiMenuResources &r, const ThumbnailLibrary::Game &game,
                       float x, float y, float maxWidth, float alpha, bool compact)
    {
        const float badgeH = compact ? 8.0f : 8.5f;
        const float pad = compact ? 2.0f : 3.5f;
        const float gap = compact ? 1.5f : 3.0f;
        const float starSize = compact ? 6.5f : 7.0f;
        const UiFontHandle font = r.captionFont;
        const bool hasScore = game.score >= 0, hasTag = game.tag != ThumbnailLibrary::Tag::None;
        const std::string rating = hasScore ? std::to_string(game.score) : std::string();
        const std::string category = hasTag ? ThumbnailLibrary::TagLabel(game.tag) : "";
        const float ratingWidth = hasScore ? ui.GetTextWidth(font, rating) : 0.0f;
        const float tagWidth = hasTag ? ui.GetTextWidth(font, category) : 0.0f;
        const int badges = static_cast<int>(hasScore) + static_cast<int>(hasTag);
        const int items = badges + static_cast<int>(game.favorite);
        const float fixed = badges * 2.0f * pad + std::max(0, items - 1) * gap +
                            (game.favorite ? starSize : 0.0f);
        const float textWidth = ratingWidth + tagWidth;
        const float maxScale = compact ? 0.96f : 1.0f;
        const float scale = textWidth > 0.0f
                                ? std::min(maxScale, std::max(0.0f, maxWidth - fixed) / textWidth)
                                : maxScale;
        auto drawBadge = [&](const std::string &label, float textW, XrColor4f fill, XrColor4f ink)
        {
            const float width = textW * scale + pad * 2.0f;
            ui.DrawQuadRounded(x, y, width, badgeH, WithAlpha(fill, alpha), 2.2f);
            ui.DrawText(font, label, x + pad, TextY(ui, font, y + badgeH / 2.0f, scale),
                        scale, WithAlpha(ink, alpha));
            x += width + gap;
        };
        if (hasScore)
            drawBadge(rating, ratingWidth, ScoreColor(game.score), {0.05f, 0.06f, 0.08f, 1.0f});
        if (hasTag)
        {
            const XrColor4f badgeColor =
                game.tag == ThumbnailLibrary::Tag::Unreleased ? XrColor4f{0.83f, 0.42f, 0.12f, 1.0f} :
                game.tag == ThumbnailLibrary::Tag::Homebrew   ? XrColor4f{0.78f, 0.19f, 0.22f, 1.0f} :
                                                                XrColor4f{0.27f, 0.29f, 0.34f, 1.0f};
            drawBadge(category, tagWidth, badgeColor, kMenuTextColor);
        }
        if (game.favorite)
            DrawFavoriteStar(ui, r, x, y + (badgeH - starSize) / 2.0f, starSize, alpha);
        return badgeH;
    }

    // A soft amber glow and outline around a card (the selected one).
    void DrawSelectedOutline(UiRenderer &ui, float x, float y, float w, float h, float radius, float alpha)
    {
        for (int i = 3; i >= 1; --i)
        {
            const float s = 1.2f + i * 1.1f;
            ui.DrawQuadRounded(x - s, y - s, w + s * 2, h + s * 2, WithAlpha({1.0f, 0.79f, 0.34f, 0.07f}, alpha), radius + s);
        }
        ui.DrawQuadRounded(x - 1.4f, y - 1.4f, w + 2.8f, h + 2.8f, WithAlpha(kMenuSelectionColor, alpha), radius + 1.4f);
    }
} // namespace

LibraryGrid::LibraryGrid(UiRenderer &ui, const UiMenuResources &resources, ThumbnailLibrary &library, float x, float y,
                         float width, float height)
    : m_ui(&ui), m_resources(&resources), m_library(&library), m_x(x), m_y(y), m_width(width), m_height(height)
{
    Selectable = true;
    // Rows step a little slower than list rows - a row of cards is a big jump.
    ScrollTimeV = 0.12f;
    ScrollTimeH = 0.09f;
    RefreshLabels();
    RememberSelected();
}

int LibraryGrid::Count() const { return static_cast<int>(m_library->Games().size()); }

float LibraryGrid::CardWidth() const
{
    return m_listView ? m_width - 4.0f : (m_width - 4.0f - kGap * (Columns() - 1)) / Columns();
}

float LibraryGrid::ThumbHeight() const
{
    return m_listView ? kListThumbWidth * ThumbnailLibrary::kHeight / ThumbnailLibrary::kWidth
                      : CardWidth() * ThumbnailLibrary::kHeight / ThumbnailLibrary::kWidth;
}

float LibraryGrid::RowHeight() const { return m_listView ? kListRowHeight + 3.0f : ThumbHeight() + kLabelHeight; }

float LibraryGrid::ContentHeight() const
{
    const int rows = (Count() + Columns() - 1) / Columns();
    return rows * RowHeight();
}

std::string LibraryGrid::Fit(UiFontHandle font, const std::string &text, float width) const
{
    if (m_ui->GetTextWidth(font, text) <= width)
        return text;
    // Cut on UTF-8 character boundaries until it fits with the ellipsis.
    std::string cut = text;
    while (!cut.empty())
    {
        do
            cut.pop_back();
        while (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0xC0) == 0x80);
        if (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0x80))
            cut.pop_back();
        while (!cut.empty() && cut.back() == ' ')
            cut.pop_back();
        if (m_ui->GetTextWidth(font, cut + kEllipsis) <= width)
            return cut + kEllipsis;
    }
    return kEllipsis;
}

void LibraryGrid::RememberSelected()
{
    const auto games = m_library->Games();
    m_selectedName = m_selected >= 0 && m_selected < static_cast<int>(games.size()) ? games[m_selected].rom.name : std::string();
}

void LibraryGrid::RefreshLabels(bool keepPosition)
{
    const auto games = m_library->Games();
    if (!keepPosition && m_labelsFor == m_library->Version() && m_labelsList == m_listView)
        return;
    if (keepPosition)
    {
        m_followSelectedRom = false;
        m_selected = std::clamp(m_selected, 0, std::max(0, Count() - 1));
        m_scrollTarget = m_scroll = std::clamp(m_scroll, 0.0f, std::max(0.0f, ContentHeight() - m_height));
        RememberSelected();
    }
    else if (m_labelsFor != m_library->Version() && m_labelsFor >= 0)
    {
        // The asynchronous identity scan can initially sort unrated games
        // alphabetically, then move them as their metadata arrives. Stay at
        // the current screen/index until the user actually selects a ROM.
        const int index = m_followSelectedRom ? m_library->IndexOf(m_selectedName) : -1;
        m_selected = index >= 0 ? index : std::clamp(m_selected, 0, std::max(0, Count() - 1));
        if (index < 0) m_followSelectedRom = false;
        RememberSelected();
        if (m_followSelectedRom)
            ScrollToSelected(false);
        else
        {
            const float limit = std::max(0.0f, ContentHeight() - m_height);
            m_scroll = std::clamp(m_scroll, 0.0f, limit);
            m_scrollTarget = std::clamp(m_scrollTarget, 0.0f, limit);
        }
    }
    m_labelsFor = m_library->Version();
    m_labelsList = m_listView;
    const UiMenuResources &r = *m_resources;
    const UiFontHandle titleFont = m_listView ? r.bodyFont : r.cardFont;
    const UiFontHandle titleBold = m_listView ? r.bodyBoldFont : r.cardBoldFont;
    const float width = m_listView ? CardWidth() - kListTextOffset - 34.0f
                                  : (CardWidth() - 2.0f) / kCardTitleScale;
    const float detailsWidth = m_listView ? CardWidth() - kListTextOffset - kListMetaWidth - 8.0f : width;
    m_titles.clear();
    m_titlesBold.clear();
    m_details.clear();
    for (const auto &game : games)
    {
        for (UiFontHandle font : {titleFont, titleBold, r.captionFont})
            m_ui->EnsureGlyphsForText(font, game.rom.name + kEllipsis);
        m_titles.push_back(Fit(titleFont, game.title, width));
        m_titlesBold.push_back(Fit(titleBold, game.title, width));
        m_details.push_back(Fit(r.captionFont, game.details, detailsWidth));
    }
}

void LibraryGrid::SetListView(bool listView)
{
    if (m_listView == listView)
        return;
    m_listView = listView;
    RefreshLabels();
    ScrollToSelected(true);
}

void LibraryGrid::SetSelectedGame(int index, bool instant, bool followRom)
{
    if (Count() == 0)
        return;
    m_selected = std::clamp(index, 0, Count() - 1);
    m_followSelectedRom = followRom;
    RememberSelected();
    ScrollToSelected(instant);
}

void LibraryGrid::ScrollToSelected(bool instant)
{
    const int row = m_selected / Columns();
    const float top = row * RowHeight();
    const float bottom = top + RowHeight() - (m_listView ? 3.0f : kGap);
    constexpr float kMargin = 4.0f;
    if (top - kMargin < m_scrollTarget)
        m_scrollTarget = top - kMargin;
    if (bottom + kMargin > m_scrollTarget + m_height)
        m_scrollTarget = bottom + kMargin - m_height;
    m_scrollTarget = std::clamp(m_scrollTarget, 0.0f, std::max(0.0f, ContentHeight() - m_height));
    if (instant)
        m_scroll = m_scrollTarget;
}

void LibraryGrid::Move(int delta)
{
    const int next = m_selected + delta;
    if (next < 0 || next >= Count())
        return;
    m_selected = next;
    m_followSelectedRom = true;
    RememberSelected();
    ScrollToSelected(false);
}

int LibraryGrid::PressedUp()
{
    if (m_selected - Columns() >= 0)
        Move(-Columns());
    return 1;
}

int LibraryGrid::PressedDown()
{
    if (m_selected + Columns() < Count())
        Move(Columns());
    else if (m_selected / Columns() < (Count() - 1) / Columns())
        Move(Count() - 1 - m_selected); // (the last row isn't full: its last card)
    return 1;
}

int LibraryGrid::PressedLeft()
{
    if (m_listView || m_selected % Columns() == 0)
        return 0; // (on to the sidebar)
    Move(-1);
    return 1;
}

int LibraryGrid::PressedRight()
{
    if (!m_listView && m_selected % Columns() < Columns() - 1)
        Move(1);
    return 1;
}

int LibraryGrid::PressedEnter()
{
    if (onPlay && m_selected < Count())
        onPlay(m_selected);
    return 1;
}

void LibraryGrid::Update(uint32_t *buttonState, uint32_t *lastButtonState, float deltaSeconds)
{
    MenuItem::Update(buttonState, lastButtonState, deltaSeconds);
    RefreshLabels();
    const float t = std::min(1.0f, deltaSeconds * 14.0f);
    m_scroll += (m_scrollTarget - m_scroll) * t;
    if (std::abs(m_scrollTarget - m_scroll) < 0.05f)
        m_scroll = m_scrollTarget;
    m_pulse = std::fmod(m_pulse + deltaSeconds, 2.0f);
}

int LibraryGrid::HitTest(float x, float y) const
{
    if (x < m_x || x > m_x + m_width || y < m_y || y > m_y + m_height)
        return -1;
    const float cy = y - m_y + m_scroll;
    const int row = static_cast<int>(cy / RowHeight());
    int column = 0;
    if (!m_listView)
    {
        const float cx = x - m_x;
        column = static_cast<int>(cx / (CardWidth() + kGap));
        if (column >= Columns() || cx - column * (CardWidth() + kGap) > CardWidth())
            return -1; // (between cards)
    }
    if (cy - row * RowHeight() > RowHeight() - (m_listView ? 3.0f : kGap))
        return -1;
    const int index = row * Columns() + column;
    return index < Count() ? index : -1;
}

bool LibraryGrid::HandlePointer(const MenuPointer &pointer)
{
    const float tx = pointer.TargetX(), ty = pointer.TargetY();
    if (tx < m_x - 2.0f || tx > m_x + m_width + 6.0f || ty < m_y || ty > m_y + m_height)
        return false;
    const float maxScroll = std::max(0.0f, ContentHeight() - m_height);
    if (pointer.scroll != 0.0f || pointer.dragging || pointer.flingY != 0.0f)
        m_followSelectedRom = false;
    if (pointer.scroll != 0.0f)
        m_scrollTarget = std::clamp(m_scrollTarget + pointer.scroll * RowHeight() * 0.5f, 0.0f, maxScroll);
    if (pointer.dragging)
    {
        // The cards follow the laser (no easing while it's held).
        m_scrollTarget = m_scroll = std::clamp(m_scroll - pointer.dragY, 0.0f, maxScroll);
        return true;
    }
    if (pointer.flingY != 0.0f)
        m_scrollTarget = std::clamp(m_scrollTarget - pointer.flingY, 0.0f, maxScroll);
    const int hit = HitTest(pointer.x, pointer.y);
    if (hit >= 0 && (pointer.moved || pointer.clicked) && hit != m_selected)
    {
        m_selected = hit;
        m_followSelectedRom = pointer.clicked;
        RememberSelected();
    }
    if (hit >= 0 && pointer.longPressed && onOptions)
    {
        if (hit != m_selected)
        {
            m_selected = hit;
            RememberSelected();
        }
        onOptions(hit);
    }
    else if (hit >= 0 && pointer.clicked && onPlay)
        onPlay(hit);
    return true;
}

void LibraryGrid::Draw(UiRenderer &ui, float offsetX, float offsetY, float alpha)
{
    if (!Visible)
        return;
    const auto games = m_library->Games();
    const UiMenuResources &r = *m_resources;
    const bool focused = Selected;
    const float x0 = m_x + offsetX, y0 = m_y + offsetY - m_scroll;
    const float cardW = CardWidth(), thumbH = ThumbHeight(), rowH = RowHeight();
    const float pulse = 0.75f + 0.25f * std::cos(m_pulse * 3.14159265f);
    const bool labelsOk = m_labelsFor == m_library->Version() && m_titles.size() == games.size();
    // Visit visible rows only instead of scanning all ROMs every render.
    const int first = std::max(0, static_cast<int>(std::floor((m_scroll - 4.0f) / rowH)) - 1) * Columns();
    const int last = std::min(static_cast<int>(games.size()),
                              (static_cast<int>(std::ceil((m_scroll + m_height + 4.0f) / rowH)) + 1) * Columns());

    ui.SetClipRect(m_x + offsetX - 6.0f, m_y + offsetY - 4.0f, m_width + 10.0f, m_height + 4.0f);
    for (int i = first; i < last; ++i)
    {
        const auto &game = games[i];
        const int row = i / Columns(), column = i % Columns();
        const float x = x0 + column * (cardW + kGap);
        const float y = y0 + row * rowH;
        if (y + rowH < m_y + offsetY - 4.0f || y > m_y + offsetY + m_height + 4.0f)
            continue;
        const bool sel = focused && i == m_selected;
        const std::string &title = !labelsOk ? game.title : sel ? m_titlesBold[i] : m_titles[i];
        const std::string &details = labelsOk ? m_details[i] : game.details;

        // The thumbnail (or, until it's made, a placeholder card).
        const float tx = m_listView ? x + 4.0f : x;
        const float ty = m_listView ? y + (kListRowHeight - thumbH) / 2.0f : y;
        const float tw = m_listView ? kListThumbWidth : cardW;
        const float radius = m_listView ? 3.0f : kThumbRadius;
        if (m_listView)
        {
            if (sel)
            {
                DrawSelectedOutline(ui, x, y, cardW, kListRowHeight, 6.0f, alpha);
                ui.DrawQuadRounded(x, y, cardW, kListRowHeight, WithAlpha(kMenuCardColor, alpha), 6.0f);
                ui.DrawQuadRounded(x, y, cardW, kListRowHeight, WithAlpha(kMenuSelectionFillColor, alpha), 6.0f);
            }
            else
                ui.DrawQuadRounded(x, y, cardW, kListRowHeight, WithAlpha(kMenuCardColor, alpha), 6.0f);
        }
        else if (sel)
            DrawSelectedOutline(ui, tx, ty, tw, thumbH, radius, alpha);
        else
            ui.DrawQuadRounded(tx - 0.8f, ty - 0.8f, tw + 1.6f, thumbH + 1.6f, WithAlpha(kMenuLineColor, alpha), radius + 0.8f);
        if (game.ready)
            ui.DrawImageRounded(game.texture, tx, ty, tw, thumbH, radius, alpha);
        else
        {
            ui.DrawQuadRounded(tx, ty, tw, thumbH, WithAlpha({0.1f, 0.107f, 0.145f, 1.0f}, alpha), radius);
            const float iconSize = m_listView ? 9.0f : 14.0f;
            if (r.icons)
                r.icons->Draw(ui, UiIconId::VbCartridge, tx + (tw - iconSize) / 2.0f, ty + (thumbH - iconSize) / 2.0f, iconSize,
                              alpha * (game.failed ? 0.3f : 0.6f * pulse));
        }
        if (game.hasPack && !m_listView)
            DrawPackBadge(ui, tx + tw - 3.5f, ty + 3.5f, kPackCardScale, alpha);

        // Name and region.
        const XrColor4f titleColor = WithAlpha(sel ? kMenuSelectionColor : kMenuTextColor, alpha);
        const XrColor4f dim = WithAlpha(kMenuDimTextColor, alpha);
        if (m_listView)
        {
            const UiFontHandle font = sel ? r.bodyBoldFont : r.bodyFont;
            const float lx = x + kListTextOffset;
            ui.DrawText(font, title, lx, TextY(ui, font, y + 8.0f), 1.0f, titleColor);
            ui.DrawText(r.captionFont, details, lx, TextY(ui, r.captionFont, y + 20.0f), 1.0f, dim);
            // Right-hand lane on the second line, separated from the
            // region label. Metadata and the RGB indicator never overlap.
            DrawMetadata(ui, r, game, x + cardW - kListMetaWidth, y + 15.75f,
                         kListMetaWidth - 6.0f, alpha, false);
            if (game.hasPack)
                DrawPackBadge(ui, x + cardW - 8.0f, y + (8.0f - kPackH / 2.0f), 1.0f, alpha);
        }
        else
        {
            const UiFontHandle font = sel ? r.cardBoldFont : r.cardFont;
            // Place the game name close to the badges, avoiding the large
            // blank gap below the cover seen in the first square-card build.
            const float badgeHeight = DrawMetadata(ui, r, game, x + 1.0f, y + thumbH + 2.0f,
                                                   cardW - 2.0f, alpha, true);
            // Keep all card titles at the same height beneath their badges.
            ui.DrawText(font, title, x + 1.0f,
                        TextY(ui, font, y + thumbH + 8.2f + badgeHeight, kCardTitleScale), kCardTitleScale, titleColor);
        }
    }

    // Hard clip at the footer; the scrollbar already indicates more games.
    const float maxScroll = std::max(0.0f, ContentHeight() - m_height);
    ui.ResetClipRect();

    if (maxScroll > 0.0f)
    {
        constexpr float kBarW = 1.5f;
        const float trackX = m_x + offsetX + m_width + 2.5f, trackY = m_y + offsetY;
        ui.DrawQuadRounded(trackX, trackY, kBarW, m_height, WithAlpha(kMenuLineColor, alpha), kBarW / 2.0f);
        const float thumb = std::max(10.0f, m_height * m_height / ContentHeight());
        ui.DrawQuadRounded(trackX, trackY + (m_height - thumb) * (m_scroll / maxScroll), kBarW, thumb,
                           WithAlpha(kMenuDimTextColor, alpha), kBarW / 2.0f);
    }
}

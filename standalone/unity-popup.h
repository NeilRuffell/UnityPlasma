#pragma once
// Unity 7 launcher popup chrome and Wayland popup windows.
//
// Geometry, colours and drawing order are ported from Unity 7.4.5
// launcher/Tooltip.cpp, QuicklistView.cpp and QuicklistMenuItem*.cpp
// (identical in 3v1n0/unity master 6d92a70). All values are in device
// independent pixels; Qt applies the output scale, so the chrome is rendered
// from vector paths at the window's actual device pixel ratio. No artwork.
#include <QWidget>
#include <QColor>
#include <QImage>
#include <QList>
#include <QPainterPath>
#include <QPointer>
#include <QVariantAnimation>

#include <QWindow>

namespace UnityPopup {

// decoration::Style ActiveShadowRadius / ActiveShadowColor (Unity defaults,
// matched by the Ambiance theme): the transparent padding around the chrome.
constexpr double ShadowRadius=8.0;
constexpr double CornerRadius=4.0;

enum class Shape { Tooltip, Quicklist };

// Everything the shared renderer needs. Tooltip and quicklist only differ in
// these values; the path, shadow, background and outline code is common.
struct ChromeSpec {
    Shape shape=Shape::Tooltip;
    double anchorWidth=14, anchorHeight=18, radius=CornerRadius, padding=ShadowRadius;
    double upperSize=-1;               // quicklist: space above the arrow, -1 = centred
    QColor tint, highlight, dot, outline, shadow;
    double highlightDivisor=1.3;       // radial highlight radius = max(w,h)/divisor
    double highlightCentreOffset=1.4;  // tooltip: centre at y = -radius/offset; 0 = y 0
    bool dots=false;
    bool blurred=false;                // compositor blur behind the chrome
};
ChromeSpec tooltipSpec(bool blurred);
ChromeSpec quicklistSpec(bool blurred,double upperSize);

// Unity's _compute_full_mask_path / ql_compute_full_mask_path for a left launcher.
QPainterPath chromePath(const ChromeSpec &spec,const QSizeF &size);
// Renders the complete chrome (masked background, blurred shadow, outline) for a
// window of the given logical size at the given device pixel ratio.
QImage renderChrome(const ChromeSpec &spec,const QSize &size,qreal dpr);
// nux::CairoGraphics::BlurSurface exponential blur (aprec 16, zprec 7), in place.
void exponentialBlur(QImage &image,int radius);

struct TooltipLayout {
    QSize size;          // window size, DIP
    QPoint position;     // window top-left relative to the anchor's coordinate space
    QRectF textRect;     // text box inside the window
};
// Tooltip::PreLayoutManagement + CalculateX/Y. anchor is Unity's tip position:
// icon centre x + icon_size/2 + 1, icon centre y.
TooltipLayout tooltipLayout(const QSizeF &textSize,const QPoint &anchor);

struct QuicklistLayout {
    QSize size;
    QPoint position;
    double upperSize=4;  // _top_size after screen-edge displacement
    double itemX=0,itemWidth=0;
    QList<QRectF> items; // one rect per visible item, window coordinates
};
// QuicklistView::PreLayoutManagement/PostLayoutManagement + SetQuicklistPosition.
// itemSizes are QuicklistMenuItem text extents; monitorBottom is the output's
// bottom edge in the anchor's coordinate space.
QuicklistLayout quicklistLayout(const QList<QSizeF> &itemSizes,const QPoint &anchor,int monitorBottom);

// QuicklistMenuItem constants (ITEM_INDENT_ABS, ITEM_MARGIN, corner radius) and
// QuicklistMenuItemSeparator size.
constexpr double ItemIndent=16, ItemMargin=4, ItemCornerRadius=3;
constexpr double SeparatorWidth=64, SeparatorHeight=7;
constexpr int MaximumWindowLabelWidth=300; // WindowedLauncherIcon MAXIMUM_QUICKLIST_WIDTH

struct Item {
    enum Kind { Label, Separator, Check, Radio };
    Kind kind=Label;
    QString key;          // routing key, never shown
    QString text;         // plain text; '_' marks a mnemonic when accel is true
    bool bold=false;      // the application identity row
    bool enabled=true;
    bool active=false;    // check / radio state
    bool accel=true;      // unity-disable-accel is false
    int maxWidth=0;       // unity-max-label-width, 0 = none
    bool selectable() const { return kind!=Separator && enabled; }
};
QSizeF itemExtents(const Item &item,const QFont &font);

// Shared Wayland popup window. A child of the launcher's layer surface through
// xdg_popup (LayerShellQt get_popup); the position is given to the compositor
// as an explicit positioner (1x1 anchor rect, top-left anchor, bottom-right
// gravity, no constraint adjustment) so neither Qt's default anchor nor the
// compositor's work-area sliding moves Unity's computed geometry.
class PopupWindow : public QWidget {
    Q_OBJECT
public:
    PopupWindow(Qt::WindowFlags flags,QWindow *parentSurface);
    QWindow *parentSurface() const { return m_parent; }
    QPoint requestedPosition() const { return m_position; }
    bool placeAt(const QPoint &position,const QSize &size);
    void setChrome(const ChromeSpec &spec);
    const ChromeSpec &chrome() const { return m_spec; }
    qreal fade() const { return m_fade; }
    static bool blurAvailable();
protected:
    void paintChrome(class QPainter &painter);
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void changeEvent(QEvent *event) override;
private:
    void applyPositioner();
    void updateBlur();
    QPointer<QWindow> m_parent;
    QPoint m_position;
    ChromeSpec m_spec;
    QImage m_cache;
    QSize m_cacheSize;
    qreal m_cacheDpr=0;
    QVariantAnimation m_fadeIn;
    qreal m_fade=1;
};

class Tooltip final : public PopupWindow {
    Q_OBJECT
public:
    explicit Tooltip(QWindow *parentSurface);
    // ShowTooltipWithTipAt: anchor in the parent surface's coordinates.
    bool showText(const QString &text,const QPoint &anchor);
    QString text() const { return m_text; }
    QPoint anchor() const { return m_anchor; }
    TooltipLayout layout() const { return m_layout; }
protected:
    void paintEvent(QPaintEvent *event) override;
private:
    QString m_text;
    QPoint m_anchor;
    TooltipLayout m_layout;
};

class Quicklist final : public PopupWindow {
    Q_OBJECT
public:
    explicit Quicklist(QWindow *parentSurface);
    bool showItems(const QList<Item> &items,const QPoint &anchor,int monitorBottom);
    // Replaces content while open (dynamic exporters); keeps the selection by key.
    void updateItems(const QList<Item> &items);
    QList<Item> items() const { return m_items; }
    QuicklistLayout layout() const { return m_layout; }
    int currentIndex() const { return m_current; }
    void selectItem(int index);
    bool activateIndex(int index);
    void dismiss();
signals:
    void activated(const QString &key);
    void dismissed();
protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void hideEvent(QHideEvent *event) override;
private:
    void relayout();
    int indexAt(const QPointF &pos) const;
    void paintItem(QPainter &painter,const Item &item,const QRectF &rect,bool selected) const;
    QList<Item> m_items;
    QPoint m_anchor;
    int m_monitorBottom=0;
    QuicklistLayout m_layout;
    int m_current=-1;
    bool m_activating=false;
};

} // namespace UnityPopup

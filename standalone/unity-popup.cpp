#include "unity-popup.h"
#include <QApplication>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QRadialGradient>
#include <QRegion>
#include <QWindow>
#include <QtMath>
#include <cmath>
#ifdef UNITYQT_HAVE_WINDOW_EFFECTS
#include <KWindowEffects>
#endif

namespace UnityPopup {

namespace {
// cairo_arc(cx,cy,r,a1,a2) with angles in degrees, clockwise on screen.
void arc(QPainterPath &path,double cx,double cy,double r,double a1,double a2)
{
    path.arcTo(QRectF(cx-r,cy-r,2*r,2*r),-a1,-(a2-a1));
}
// QuicklistMenuItem::Align
double align(double value)
{
    const double fraction=value-int(value);
    return fraction!=0.5 ? int(value)+0.5 : value;
}
QString displayText(const Item &item,int *mnemonic=nullptr)
{
    if (mnemonic) *mnemonic=-1;
    if (!item.accel) return item.text;
    QString out;
    for (qsizetype i=0;i<item.text.size();++i) {
        const QChar ch=item.text.at(i);
        if (ch==u'_' && i+1<item.text.size()) {
            if (item.text.at(i+1)==u'_') {out+=u'_';++i;continue;}
            if (mnemonic && *mnemonic<0) *mnemonic=int(out.size());
            continue;
        }
        out+=ch;
    }
    return out;
}
QFont itemFont(const QFont &base,const Item &item)
{
    QFont font=base;
    font.setBold(item.bold);
    return font;
}
}

ChromeSpec tooltipSpec(bool blurred)
{
    // Tooltip::UpdateTexture: without a blurred background Unity makes the
    // tint and highlight opaque.
    ChromeSpec s;
    s.shape=Shape::Tooltip;
    s.anchorWidth=14; s.anchorHeight=18;
    s.tint=QColor::fromRgbF(0.074f,0.074f,0.074f,blurred ? 0.80f : 1.0f);
    s.highlight=QColor::fromRgbF(1,1,1,blurred ? 0.8f : 1.0f);
    s.dot=QColor::fromRgbF(1,1,1,blurred ? 0.20f : 1.0f);
    s.outline=QColor::fromRgbF(1,1,1,0.15f);
    s.shadow=QColor::fromRgbF(0,0,0,0.647f);
    s.highlightDivisor=1.3; s.highlightCentreOffset=1.4;
    s.dots=false; s.blurred=blurred;
    return s;
}

ChromeSpec quicklistSpec(bool blurred,double upperSize)
{
    ChromeSpec s;
    s.shape=Shape::Quicklist;
    s.anchorWidth=10; s.anchorHeight=18;
    s.upperSize=upperSize;
    s.tint=QColor::fromRgbF(0,0,0,blurred ? 0.60f : 1.0f);
    s.highlight=QColor::fromRgbF(1,1,1,0.35f);
    s.dot=QColor::fromRgbF(1,1,1,0.03f);
    s.outline=QColor::fromRgbF(1,1,1,0.40f);
    s.shadow=QColor::fromRgbF(0,0,0,0.647f);
    s.highlightDivisor=1.6; s.highlightCentreOffset=0;
    s.dots=true; s.blurred=blurred;
    return s;
}

QPainterPath chromePath(const ChromeSpec &s,const QSizeF &size)
{
    const double w=size.width(),h=size.height(),p=s.padding,r=s.radius;
    const double aw=s.anchorWidth,ah=s.anchorHeight;
    QPainterPath path;
    if (s.shape==Shape::Tooltip) {
        path.moveTo(p+aw,p);                       // 0
        path.lineTo(w-p-r,p);                      // 1
        arc(path,w-p-r,p+r,r,-90,0);               // 3
        path.lineTo(w-p,h-r-p);                    // 4
        arc(path,w-p-r,h-p-r,r,0,90);              // 6
        path.lineTo(aw+p,h-p);                     // 7
        path.lineTo(p,h/2.0);                      // 8
    } else {
        const double free=h-2.0*r-ah-2.0*p;
        if (free<0) return {};
        const double toAnchor=s.upperSize<0 ? free/2.0 : s.upperSize>free ? 0.0 : free-s.upperSize;
        path.moveTo(p+aw+r,p);                     // 1
        path.lineTo(w-p-r,p);                      // 2
        arc(path,w-p-r,p+r,r,-90,0);               // 4
        path.lineTo(w-p,h-r-p);                    // 5
        arc(path,w-p-r,h-p-r,r,0,90);              // 7
        path.lineTo(aw+p+r,h-p);                   // 8
        arc(path,aw+p+r,h-p-r,r,90,180);           // 10
        path.lineTo(p+aw,h-p-r-toAnchor);          // 11
        path.lineTo(p,h-p-r-toAnchor-ah/2.0);      // 12 (arrow tip)
        path.lineTo(p+aw,h-p-r-toAnchor-ah);       // 13
        path.lineTo(p+aw,p+r);                     // 14
        arc(path,p+aw+r,p+r,r,180,270);
    }
    path.closeSubpath();
    // cairo_translate(cr, -0.5, -0.5): one-pixel strokes on pixel centres.
    path.translate(-0.5,-0.5);
    return path;
}

void exponentialBlur(QImage &image,int radius)
{
    if (radius<1 || image.isNull()) return;
    if (image.format()!=QImage::Format_ARGB32_Premultiplied)
        image=image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    constexpr int aprec=16,zprec=7;
    const int alpha=int((1<<aprec)*(1.0f-std::exp(-2.3f/(radius+1.0f))));
    const int width=image.width(),height=image.height();
    auto inner=[&](uchar *pixel,int *z){
        for (int c=0;c<4;++c) {
            z[c]+=(alpha*((int(pixel[c])<<zprec)-z[c]))>>aprec;
            pixel[c]=uchar(z[c]>>zprec);
        }
    };
    for (int y=0;y<height;++y) {
        uchar *line=image.scanLine(y);
        int z[4]; for (int c=0;c<4;++c) z[c]=line[c]<<zprec;
        for (int x=1;x<width;++x) inner(line+4*x,z);
        for (int x=width-2;x>=0;--x) inner(line+4*x,z);
    }
    const qsizetype stride=image.bytesPerLine();
    uchar *bits=image.bits();
    for (int x=0;x<width;++x) {
        uchar *column=bits+4*x;
        int z[4]; for (int c=0;c<4;++c) z[c]=column[c]<<zprec;
        for (int y=1;y<height;++y) inner(column+y*stride,z);
        for (int y=height-2;y>=0;--y) inner(column+y*stride,z);
    }
}

QImage renderChrome(const ChromeSpec &s,const QSize &size,qreal dpr)
{
    const QSize device(qCeil(size.width()*dpr),qCeil(size.height()*dpr));
    if (device.isEmpty()) return {};
    const QSizeF logical(size);
    const QPainterPath path=chromePath(s,logical);
    auto layer=[&]{
        QImage image(device,QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(dpr);
        image.fill(Qt::transparent);
        return image;
    };
    // tint_dot_hl / ql_tint_dot_hl: tint, optional 4x4 dot pattern, radial glow.
    QImage background=layer();
    {
        QPainter p(&background);
        p.fillRect(QRectF(QPointF(),logical),s.tint);
        if (s.dots) {
            QPainterPath dots;
            for (double y=0;y<logical.height();y+=4)
                for (double x=0;x<logical.width();x+=4) {
                    dots.addRect(x,y,1,1);
                    dots.addRect(x+2,y+2,1,1);
                }
            p.fillPath(dots,s.dot);
        }
        const double radius=std::max(logical.width(),logical.height())/s.highlightDivisor;
        const QPointF centre(logical.width()/2.0,
                             s.highlightCentreOffset>0 ? -radius/s.highlightCentreOffset : 0.0);
        QRadialGradient glow(centre,radius);
        glow.setColorAt(0,s.highlight);
        glow.setColorAt(1,QColor::fromRgbF(1,1,1,0));
        p.fillRect(QRectF(QPointF(),logical),glow);
        // texture_mask_: the chrome path, anti-aliased.
        QImage mask=layer();
        {
            QPainter m(&mask);
            m.setRenderHint(QPainter::Antialiasing);
            m.fillPath(path,Qt::white);
        }
        p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        p.drawImage(QPointF(),mask);
    }
    // texture_outline_: blurred shadow of the path, cleared inside, 1 DIP outline.
    QImage outline=layer();
    {
        QPainter p(&outline);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillPath(path,s.shadow);
    }
    exponentialBlur(outline,int(std::round(s.padding*dpr/2.0)));
    outline.setDevicePixelRatio(dpr);
    {
        QPainter p(&outline);
        p.setRenderHint(QPainter::Antialiasing);
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        p.fillPath(path,Qt::black);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.strokePath(path,QPen(s.outline,1.0));
    }
    {
        QPainter p(&background);
        p.drawImage(QPointF(),outline);
    }
    return background;
}

TooltipLayout tooltipLayout(const QSizeF &textSize,const QPoint &anchor)
{
    constexpr double p=ShadowRadius,r=CornerRadius,aw=14,ah=18,textPadding=8,minText=100;
    const int tw=qCeil(textSize.width()),th=qCeil(textSize.height());
    const double textWidth=std::max(minText,tw+2*textPadding);
    double space=p+r;
    if (th<ah) space+=int((ah-th)/2);
    const double left=p+aw,right=p+r;
    TooltipLayout l;
    l.size=QSize(qCeil(left+textWidth+right),qCeil(space+th+space+1));
    l.textRect=QRectF(left,space,textWidth,th);
    l.position=QPoint(anchor.x()-int(p),anchor.y()-int(ah/2)-int(r)-int(p));
    return l;
}

QuicklistLayout quicklistLayout(const QList<QSizeF> &itemSizes,const QPoint &anchor,int monitorBottom)
{
    constexpr double p=ShadowRadius,r=CornerRadius,aw=10,ah=18,topSize=4,minWidth=140;
    double total=0,maxWidth=0;
    for (const auto &s:itemSizes) {total+=qCeil(s.height());maxWidth=std::max<double>(maxWidth,qCeil(s.width()));}
    double bottom,top;
    if (total<ah) {bottom=int((ah-total)/2)+p+r;top=bottom-1;}
    else {bottom=p+r;top=bottom-1;}   // OFFSET_CORRECTION
    QuicklistLayout l;
    l.itemX=p+aw+r-1;                  // LEFT_PADDING_CORRECTION
    l.itemWidth=std::max(minWidth,maxWidth);
    l.size=QSize(qCeil(l.itemX+l.itemWidth+p+r),qCeil(top+total+bottom));
    double y=top;
    for (const auto &s:itemSizes) {
        l.items.append(QRectF(l.itemX,y,l.itemWidth,qCeil(s.height())));
        y+=qCeil(s.height());
    }
    // SetQuicklistPosition (left launcher): push the arrow down inside the
    // chrome so the window ends at the monitor's bottom edge.
    auto top0=[&](double upper){return anchor.y()-int(ah/2)-upper-r-p;};
    const double offscreen=top0(topSize)+l.size.height()-monitorBottom;
    l.upperSize=itemSizes.isEmpty() ? 0 : offscreen>0 ? offscreen+topSize : topSize;
    l.position=QPoint(anchor.x()-int(p),int(top0(l.upperSize)));
    return l;
}

QSizeF itemExtents(const Item &item,const QFont &font)
{
    if (item.kind==Item::Separator) return {SeparatorWidth,SeparatorHeight};
    const QFontMetricsF fm(itemFont(font,item));
    double tw=fm.horizontalAdvance(displayText(item));
    if (item.maxWidth>0) tw=std::min<double>(tw,item.maxWidth);
    return {double(qCeil(qCeil(tw)+ItemIndent+3*ItemMargin)),double(qCeil(qCeil(fm.height())+2*ItemMargin))};
}

// --- shared popup window ---------------------------------------------------

PopupWindow::PopupWindow(Qt::WindowFlags flags,QWindow *parentSurface)
    : QWidget(nullptr,flags|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint),m_parent(parentSurface)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    // CairoBaseWindow FADE_DURATION.
    m_fadeIn.setDuration(80);
    m_fadeIn.setStartValue(0.0);
    m_fadeIn.setEndValue(1.0);
    connect(&m_fadeIn,&QVariantAnimation::valueChanged,this,[this](const QVariant &v){m_fade=v.toReal();update();});
    if (parentSurface) setScreen(parentSurface->screen());
}

bool PopupWindow::blurAvailable()
{
#ifdef UNITYQT_HAVE_WINDOW_EFFECTS
    return KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind);
#else
    return false;
#endif
}

void PopupWindow::applyPositioner()
{
    auto *w=windowHandle();
    if (!w || !m_parent) return;
    w->setTransientParent(m_parent);
    w->setProperty("_q_waylandPopupAnchorRect",QRect(m_position,QSize(1,1)));
    w->setProperty("_q_waylandPopupAnchor",QVariant::fromValue(Qt::Edges(Qt::TopEdge|Qt::LeftEdge)));
    w->setProperty("_q_waylandPopupGravity",QVariant::fromValue(Qt::Edges(Qt::BottomEdge|Qt::RightEdge)));
    w->setProperty("_q_waylandPopupConstraintAdjustment",0u);
}

bool PopupWindow::placeAt(const QPoint &position,const QSize &size)
{
    if (!m_parent) return false;
    m_position=position;
    winId();
    applyPositioner();
    // Qt repositions a mapped xdg_popup from the (updated) positioner.
    setGeometry(QRect(m_parent->mapToGlobal(position),size));
    const QPainterPath path=chromePath(m_spec,QSizeF(size));
    if (auto *w=windowHandle()) {
        // Input only where the chrome is drawn (Unity's FindAreaUnderMouse
        // ignores the transparent shadow padding); tooltips take none at all.
        if (!(windowFlags() & Qt::WindowTransparentForInput))
            w->setMask(QRegion(path.toFillPolygon().toPolygon()));
    }
    updateBlur();
    update();
    return true;
}

void PopupWindow::setChrome(const ChromeSpec &spec)
{
    m_spec=spec;
    m_cacheSize={};
    update();
}

void PopupWindow::updateBlur()
{
#ifdef UNITYQT_HAVE_WINDOW_EFFECTS
    if (auto *w=windowHandle()) {
        const QPainterPath path=chromePath(m_spec,QSizeF(size()));
        KWindowEffects::enableBlurBehind(w,m_spec.blurred,QRegion(path.toFillPolygon().toPolygon()));
    }
#endif
}

void PopupWindow::paintChrome(QPainter &painter)
{
    const qreal dpr=devicePixelRatioF();
    if (m_cacheSize!=size() || !qFuzzyCompare(m_cacheDpr,dpr)) {
        m_cache=renderChrome(m_spec,size(),dpr);
        m_cacheSize=size();
        m_cacheDpr=dpr;
    }
    painter.drawImage(QPointF(),m_cache);
}

void PopupWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updateBlur();
    m_fade=0;
    m_fadeIn.stop();
    m_fadeIn.start();
}

void PopupWindow::hideEvent(QHideEvent *event)
{
    m_fadeIn.stop();
    m_fade=1;
    QWidget::hideEvent(event);
}

void PopupWindow::changeEvent(QEvent *event)
{
    if (event->type()==QEvent::FontChange) m_cacheSize={};
    QWidget::changeEvent(event);
}

// --- tooltip -----------------------------------------------------------------

Tooltip::Tooltip(QWindow *parentSurface)
    : PopupWindow(Qt::ToolTip|Qt::WindowTransparentForInput|Qt::WindowDoesNotAcceptFocus,parentSurface)
{
    setObjectName(QStringLiteral("unityLauncherTooltip"));
    setFocusPolicy(Qt::NoFocus);
}

bool Tooltip::showText(const QString &text,const QPoint &anchor)
{
    if (text.isEmpty() || !parentSurface()) return false;
    const QFontMetricsF fm(font());
    const QSizeF textSize(fm.horizontalAdvance(text),fm.height());
    m_text=text;
    m_anchor=anchor;
    m_layout=tooltipLayout(textSize,anchor);
    setChrome(tooltipSpec(blurAvailable()));
    if (!placeAt(m_layout.position,m_layout.size)) return false;
    if (!isVisible()) show();
    return true;
}

void Tooltip::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setOpacity(fade());
    paintChrome(p);
    p.setPen(Qt::white);    // StaticCairoText default colour
    p.setFont(font());
    p.drawText(m_layout.textRect,Qt::AlignCenter|Qt::TextSingleLine,m_text);
}

// --- quicklist ---------------------------------------------------------------

Quicklist::Quicklist(QWindow *parentSurface)
    : PopupWindow(Qt::Popup,parentSurface)
{
    setObjectName(QStringLiteral("unityLauncherQuicklist"));
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

void Quicklist::relayout()
{
    QList<QSizeF> sizes;
    for (const auto &item:m_items) sizes.append(itemExtents(item,font()));
    m_layout=quicklistLayout(sizes,m_anchor,m_monitorBottom);
    setChrome(quicklistSpec(blurAvailable(),m_layout.upperSize));
    placeAt(m_layout.position,m_layout.size);
}

bool Quicklist::showItems(const QList<Item> &items,const QPoint &anchor,int monitorBottom)
{
    if (items.isEmpty() || !parentSurface()) return false;
    m_items=items;
    m_anchor=anchor;
    m_monitorBottom=monitorBottom;
    m_current=-1;
    relayout();
    if (!isVisible()) show();
    activateWindow();
    setFocus(Qt::PopupFocusReason);
    return isVisible();
}

void Quicklist::updateItems(const QList<Item> &items)
{
    if (items.isEmpty()) {dismiss();return;}
    const QString key=m_current>=0 && m_current<m_items.size() ? m_items[m_current].key : QString();
    m_items=items;
    m_current=-1;
    for (int i=0;i<m_items.size();++i)
        if (!key.isEmpty() && m_items[i].key==key && m_items[i].selectable()) m_current=i;
    if (isVisible()) relayout();
}

void Quicklist::selectItem(int index)
{
    const int target=index>=0 && index<m_items.size() && m_items[index].selectable() ? index : -1;
    if (target==m_current) return;
    m_current=target;
    update();
}

bool Quicklist::activateIndex(int index)
{
    if (index<0 || index>=m_items.size() || !m_items[index].selectable() || m_activating) return false;
    const QString key=m_items[index].key;
    m_activating=true;
    hide();
    m_activating=false;
    emit activated(key);
    return true;
}

void Quicklist::dismiss()
{
    if (isVisible()) hide();
}

int Quicklist::indexAt(const QPointF &pos) const
{
    for (int i=0;i<m_layout.items.size();++i)
        if (m_layout.items[i].contains(pos)) return i;
    return -1;
}

void Quicklist::mouseMoveEvent(QMouseEvent *event)
{
    const int index=indexAt(event->position());
    if (index>=0) selectItem(index);
    else if (m_current>=0) selectItem(-1);
}

void Quicklist::leaveEvent(QEvent *event)
{
    selectItem(-1);
    PopupWindow::leaveEvent(event);
}

void Quicklist::mouseReleaseEvent(QMouseEvent *event)
{
    // RecvMouseUp + RecvMouseClick: activate the item under the pointer (if
    // selectable), and a click anywhere in the quicklist closes it.
    const int index=indexAt(event->position());
    if (index>=0 && m_items[index].selectable()) activateIndex(index);
    else if (rect().contains(event->position().toPoint())) dismiss();
}

void Quicklist::keyPressEvent(QKeyEvent *event)
{
    const int count=int(m_items.size());
    auto selectable=[&](int i){return i>=0 && i<count && m_items[i].selectable();};
    switch (event->key()) {
    case Qt::Key_PageUp:
    case Qt::Key_Home: {
        int target=-1;
        do ++target; while (!selectable(target) && target<count);
        if (target<count) selectItem(target);
        break;
    }
    case Qt::Key_PageDown:
    case Qt::Key_End: {
        int target=count;
        do --target; while (!selectable(target) && target>=0);
        if (target>=0) selectItem(target);
        break;
    }
    case Qt::Key_Up: {
        int target=m_current;
        bool loopBack=false;
        if (target<=0) target=count;
        do {
            --target;
            if (!loopBack && target==0 && !selectable(target)) {loopBack=true;target=count-1;}
        } while (!selectable(target) && target>=0);
        if (target>=0) selectItem(target);
        break;
    }
    case Qt::Key_Down: {
        int target=m_current;
        bool loopBack=false;
        if (target>=count-1) target=-1;
        do {
            ++target;
            if (!loopBack && target==count-1 && !selectable(target)) {loopBack=true;target=0;}
        } while (!selectable(target) && target<count);
        if (target<count) selectItem(target);
        break;
    }
    case Qt::Key_Left:
    case Qt::Key_Escape:
        dismiss();
        break;
    case Qt::Key_Space:
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (selectable(m_current)) activateIndex(m_current);
        break;
    default:
        PopupWindow::keyPressEvent(event);
        return;
    }
    event->accept();
}

void Quicklist::hideEvent(QHideEvent *event)
{
    m_current=-1;
    PopupWindow::hideEvent(event);
    if (!m_activating) emit dismissed();
}

void Quicklist::paintItem(QPainter &painter,const Item &item,const QRectF &rect,bool selected) const
{
    const qreal dpr=devicePixelRatioF();
    QImage layer(qCeil(rect.width()*dpr),qCeil(rect.height()*dpr),QImage::Format_ARGB32_Premultiplied);
    layer.setDevicePixelRatio(dpr);
    layer.fill(Qt::transparent);
    const double w=rect.width(),h=rect.height();
    {
        QPainter p(&layer);
        p.setRenderHint(QPainter::Antialiasing);
        if (item.kind==Item::Separator) {
            // QuicklistMenuItemSeparator: 1 px white 0.5, drawn with the
            // premultiplied (0.5,0.5,0.5,0.5) modulation = white at 0.25.
            p.setPen(QPen(QColor::fromRgbF(1,1,1,0.25f),1.0,Qt::SolidLine,Qt::FlatCap));
            p.drawLine(QPointF(0,h/2.0),QPointF(w,h/2.0));
        } else {
            const bool prelight=selected && item.enabled;
            if (prelight) {
                QPainterPath highlight;
                highlight.addRoundedRect(QRectF(0,0,w,h),ItemCornerRadius,ItemCornerRadius);
                p.fillPath(highlight,Qt::white);
            }
            // Prelit content is knocked out of the white highlight (colour 0
            // drawn with the SOURCE operator), revealing the quicklist background.
            const QColor ink=prelight ? QColor(Qt::transparent) : QColor(Qt::white);
            if (prelight) p.setCompositionMode(QPainter::CompositionMode_Source);
            if (item.kind==Item::Check && item.active) {
                QPainterPath mark;
                const double x=align((ItemIndent-16.0+ItemMargin)/2.0)+3,y=align((h-16.0)/2.0)+1;
                mark.moveTo(x+0,y+6); mark.lineTo(x+0,y+8); mark.lineTo(x+4,y+12); mark.lineTo(x+6,y+12);
                mark.lineTo(x+15,y+1); mark.lineTo(x+15,y+0); mark.lineTo(x+14,y+0); mark.lineTo(x+5,y+9);
                mark.lineTo(x+1,y+5); mark.closeSubpath();
                p.fillPath(mark,ink);
            } else if (item.kind==Item::Radio && item.active) {
                QPainterPath dot;
                dot.addEllipse(QPointF(align((ItemIndent+ItemMargin)/2.0),align(h/2.0)),3.5,3.5);
                p.fillPath(dot,ink);
            }
            int mnemonic=-1;
            QString text=displayText(item,&mnemonic);
            const QFont font=itemFont(this->font(),item);
            const QFontMetricsF fm(font);
            const double x=2*ItemMargin+ItemIndent;
            if (item.maxWidth>0 && fm.horizontalAdvance(text)>item.maxWidth) {
                text=fm.elidedText(text,Qt::ElideRight,item.maxWidth);
                mnemonic=-1;
            }
            const double th=qCeil(fm.height());
            const QRectF textRect(x,(h-th)/2.0,w-x,th);
            p.setFont(font);
            p.setPen(ink);
            p.drawText(textRect,Qt::AlignLeft|Qt::AlignTop|Qt::TextSingleLine,text);
            if (mnemonic>=0 && mnemonic<text.size()) {
                // pango_layout_set_markup_with_accel underlines the accelerator.
                const double ux=x+fm.horizontalAdvance(text.left(mnemonic));
                const double uw=fm.horizontalAdvance(text.mid(mnemonic,1));
                const double uy=textRect.top()+fm.ascent()+fm.underlinePos();
                p.fillRect(QRectF(ux,uy,uw,std::max(1.0,fm.lineWidth())),ink);
            }
        }
    }
    painter.save();
    // QuicklistMenuItem::Draw: disabled items at 0.35.
    if (!item.enabled && item.kind!=Item::Separator) painter.setOpacity(painter.opacity()*0.35);
    painter.drawImage(rect.topLeft(),layer);
    painter.restore();
}

void Quicklist::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setOpacity(fade());
    paintChrome(p);
    for (int i=0;i<m_items.size() && i<m_layout.items.size();++i)
        paintItem(p,m_items[i],m_layout.items[i],i==m_current);
}

} // namespace UnityPopup

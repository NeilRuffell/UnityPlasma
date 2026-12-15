/* Independent source-derived GTK3 reference probe. Not part of runtime. */
#include <gtk/gtk.h>
#include <cairo.h>
#include <stdio.h>
#include <string.h>

static unsigned errors = 0;
static void parse_error(GtkCssProvider *p, GtkCssSection *s, const GError *e, gpointer unused) {
    (void)p; (void)s; (void)unused;
    fprintf(stderr, "CSS diagnostic: %s\n", e->message);
    if (e->domain != GTK_CSS_PROVIDER_ERROR || e->code != GTK_CSS_PROVIDER_ERROR_DEPRECATED)
        ++errors;
}
/* Matched untruncated title trial: Unity DecorationStyle::DrawTitle uses
 * a 96-DPI Pango context; PanelMenuView centers its natural logical extent.
 * Host Pango/font and GTK are not a substitute for a Xenial VM. */
static int capture_title(GtkStyleContext *ctx, cairo_surface_t *strip, int h, const char *dir,
                         const char *id, const char *title, gboolean active) {
    const double dpr = h / 24.0;
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, (int)(240*dpr), h);
    cairo_t *bg = cairo_create(s);
    cairo_set_source_surface(bg, strip, 0, 0);
    cairo_pattern_set_extend(cairo_get_source(bg), CAIRO_EXTEND_REPEAT);
    cairo_paint(bg);
    cairo_destroy(bg);
    cairo_surface_set_device_scale(s,dpr,dpr);
    cairo_t *cr = cairo_create(s);
    PangoContext *pc = pango_font_map_create_context(pango_cairo_font_map_get_default());
    PangoFontDescription *desc = pango_font_description_from_string("Ubuntu Bold 11");
    pango_context_set_font_description(pc,desc);
    pango_context_set_language(pc,gtk_get_default_language());
    pango_cairo_context_set_resolution(pc,96.0);
    PangoFont *font = pango_context_load_font(pc,desc);
    PangoFontDescription *actual = font ? pango_font_describe(font) : NULL;
    int ok = actual && g_ascii_strcasecmp(pango_font_description_get_family(actual),"Ubuntu")==0;
    PangoLayout *layout = pango_layout_new(pc);
    pango_layout_set_height(layout,-1);
    pango_layout_set_text(layout,title,-1);
    int w=0,lh=0;
    pango_layout_get_pixel_size(layout,&w,&lh);
    int px = (int)(6*dpr+0.5);
    int py = (int)((h-lh*dpr)/2);
    gtk_style_context_save(ctx);
    gtk_style_context_add_class(ctx,"panel-title");
    gtk_style_context_set_state(ctx,active ? GTK_STATE_FLAG_NORMAL : GTK_STATE_FLAG_BACKDROP);
    GdkRGBA fg;
    gtk_style_context_get_color(ctx,gtk_style_context_get_state(ctx),&fg);
    const double expected_red=active ? 223.0/255.0 : 128.0/255.0;
    if (fg.red < expected_red-0.004 || fg.red > expected_red+0.004) ok=0;
    cairo_translate(cr,px/dpr,py/dpr);
    gtk_render_layout(ctx,cr,0,0,layout);
    gtk_style_context_restore(ctx);
    char *name=g_strdup_printf("%s/gtk-title-%s-%d.png",dir,id,h);
    if(cairo_surface_write_to_png(s,name)!=CAIRO_STATUS_SUCCESS) ok=0;
    printf("title %s %d DPR %.2f logical layout %dx%d origin %d,%d family %s active %d foreground %.6f %.6f %.6f match %d\n",
        id,h,dpr,w,lh,px,py,actual ? pango_font_description_get_family(actual) : "unavailable",active,fg.red,fg.green,fg.blue,ok);
    g_free(name);
    if(actual) pango_font_description_free(actual);
    if(font) g_object_unref(font);
    pango_font_description_free(desc);
    g_object_unref(layout); g_object_unref(pc);
    cairo_destroy(cr); cairo_surface_destroy(s);
    return ok ? 0 : 7;
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    if (!gtk_init_check(NULL, NULL)) { fprintf(stderr, "GTK display unavailable\n"); return 3; }
    printf("GTK runtime %u.%u.%u\n",gtk_get_major_version(),gtk_get_minor_version(),gtk_get_micro_version());
    GtkCssProvider *provider = gtk_css_provider_new();
    GError *err = NULL;
    g_signal_connect(provider, "parsing-error", G_CALLBACK(parse_error), NULL);
    if (!gtk_css_provider_load_from_path(provider, argv[1], &err)) {
        fprintf(stderr, "CSS load error: %s\n", err ? err->message : "unknown");
        g_clear_error(&err);
        ++errors;
    }
    GtkStyleContext *ctx = gtk_style_context_new();
    GtkWidgetPath *path = gtk_widget_path_new();
    /* PanelStyle.cpp GetStyleContext(TITLE) */
    gtk_widget_path_append_type(path, GTK_TYPE_WIDGET);
    gtk_widget_path_append_type(path, GTK_TYPE_WIDGET);
    gtk_widget_path_iter_set_object_name(path, -1, "UnityPanelWidget");
    gtk_style_context_set_path(ctx, path);
    gtk_style_context_add_class(ctx, "background");
    gtk_style_context_add_class(ctx, "gnome-panel-menu-bar");
    gtk_style_context_add_class(ctx, "unity-panel");
    gtk_style_context_add_provider(ctx, GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_USER);
    const int heights[] = {24,30,36,42,48};
    int status = 0;
    for (int i=0;i<5;++i) {
        int h = heights[i];
        /* Unity renders a 1px-wide physical texture and repeats it horizontally. */
        cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,1,h);
        cairo_t *cr = cairo_create(s);
        gtk_render_background(ctx,cr,0,0,1,h);
        gtk_render_frame(ctx,cr,0,0,1,h);
        cairo_surface_flush(s);
        const unsigned char *data = cairo_image_surface_get_data(s);
        int stride = cairo_image_surface_get_stride(s);
        guint32 top = 0, bottom = 0;
        memcpy(&top, data, sizeof(top));
        memcpy(&bottom, data + (h-1)*stride, sizeof(bottom));
        printf("height %d top %08x bottom %08x\n", h, top, bottom);
        /* Reject fallback/non-opaque renders independently of candidate. */
        if ((top >> 24) != 255 || (bottom >> 24) != 255 ||
            ((top >> 16) & 255) < 90 || ((top >> 16) & 255) > 105 ||
            ((bottom >> 16) & 255) < 55 || ((bottom >> 16) & 255) > 70 ||
            top == bottom) status=6;
        char *name = g_strdup_printf("%s/gtk-strip-%d.png",argv[2],h);
        if (cairo_surface_write_to_png(s,name) != CAIRO_STATUS_SUCCESS) status=4;
        cairo_surface_t *wide = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,1366,h);
        cairo_t *wc = cairo_create(wide);
        cairo_set_source_surface(wc,s,0,0);
        cairo_pattern_set_extend(cairo_get_source(wc),CAIRO_EXTEND_REPEAT);
        cairo_paint(wc);
        g_free(name);
        name = g_strdup_printf("%s/gtk-panel-%d.png",argv[2],h);
        if(cairo_surface_write_to_png(wide,name)!=CAIRO_STATUS_SUCCESS) status=4;
        g_free(name);
        cairo_destroy(wc); cairo_surface_destroy(wide);
        if(capture_title(ctx,s,h,argv[2],"desktop","Ubuntu Desktop",TRUE)!=0) status=7;
        if(capture_title(ctx,s,h,argv[2],"files","Files",TRUE)!=0) status=7;
        if(capture_title(ctx,s,h,argv[2],"settings","System Settings",TRUE)!=0) status=7;
        if(capture_title(ctx,s,h,argv[2],"inactive","Ubuntu Desktop",FALSE)!=0) status=7;
        cairo_destroy(cr); cairo_surface_destroy(s);
    }
    gtk_style_context_add_class(ctx, "panel-title");
    GdkRGBA color;
    gtk_style_context_get_color(ctx,GTK_STATE_FLAG_NORMAL,&color);
    printf("title foreground rgba %.6f %.6f %.6f %.6f\n",color.red,color.green,color.blue,color.alpha);
    printf("CSS errors excluding deprecated diagnostics: %u\n",errors);
    gtk_widget_path_unref(path); g_object_unref(ctx); g_object_unref(provider);
    return status ? status : errors ? 5 : 0;
}

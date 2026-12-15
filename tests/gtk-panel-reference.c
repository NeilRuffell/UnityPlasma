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

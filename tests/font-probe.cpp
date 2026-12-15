#include <QGuiApplication>
#include <QFont>
#include <QFontInfo>
#include <QFontDatabase>
#include <QRawFont>
#include <QDir>
#include <QTextStream>
#include <QDebug>

static QFont requested(const QString &family, int size, bool bold = false)
{
    QFont font(family, size);
    font.setBold(bold);
    return font;
}

static bool check(const char *role, const QFont &font, const QString &path)
{
    QRawFont expected(path, 16);
    QRawFont actual = QRawFont::fromFont(font);
    QFontInfo info(font);
    bool ok = actual.isValid() && expected.isValid();
    for (const char *table : {"head", "name", "glyf"}) {
        const auto bytes = expected.fontTable(table);
        ok = ok && !bytes.isEmpty() && actual.fontTable(table) == bytes;
    }
    qInfo().noquote() << "UNITY_FONT" << role << "requested" << font.toString()
                      << "resolved" << info.family() << info.styleName()
                      << "size" << info.pointSizeF() << "expected_file" << path
                      << "exact_tables" << ok;
    return ok;
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() == 2 && args[1] == "--installed-defaults") {
        const auto families = QFontDatabase::families(QFontDatabase::Latin);
        const auto regular = requested("Ubuntu", 11);
        const auto bold = requested("Ubuntu", 11, true);
        const auto mono = requested("Ubuntu Mono", 13);
        const QFontInfo regInfo(regular), boldInfo(bold), monoInfo(mono);
        const bool ui = families.contains("Ubuntu") && regInfo.family() == "Ubuntu"
                        && !regInfo.bold() && boldInfo.family() == "Ubuntu" && boldInfo.bold();
        const bool fixed = families.contains("Ubuntu Mono") && monoInfo.family() == "Ubuntu Mono";
        qInfo() << "UNITY_INSTALLED_FONT_DEFAULTS" << "ui" << ui << "fixed" << fixed
                << regInfo.family() << boldInfo.family() << monoInfo.family();
        QTextStream out(stdout);
        if (ui || fixed) {
            out << "[General]\n";
            if (ui) out << "font=" << regular.toString() << "\nmenuFont=" << regular.toString() << "\n";
            if (fixed) out << "fixed=" << mono.toString() << "\n";
            if (ui) out << "[WM]\nactiveFont=" << bold.toString() << "\n";
        }
        return 0;
    }
    if (args.size() != 3 || (args[1] != "--prepare" && args[1] != "--verify"))
        return 2;
    const QDir dir(args[2]);
    const auto regular = requested("Ubuntu", 11);
    const auto bold = requested("Ubuntu", 11, true);
    const auto mono = requested("Ubuntu Mono", 13);
    bool ok = check("interface", regular, dir.filePath("Ubuntu-R.ttf"));
    ok = check("title", bold, dir.filePath("Ubuntu-B.ttf")) && ok;
    ok = check("monospace", mono, dir.filePath("UbuntuMono-R.ttf")) && ok;
    if (args[1] == "--verify") {
        const auto effective = QGuiApplication::font();
        ok = check("effective-default", effective, dir.filePath("Ubuntu-R.ttf")) && ok;
        ok = effective.family() == "Ubuntu" && effective.pointSizeF() == 11 && !effective.bold() && ok;
        qInfo() << "UNITY_FONT_WAYLAND" << app.platformName() << ok;
        return ok && app.platformName() == "wayland" ? 0 : 1;
    }
    if (!ok)
        return 1;
    QTextStream out(stdout);
    out << "[General]\nfont=" << regular.toString()
        << "\nmenuFont=" << regular.toString()
        << "\nfixed=" << mono.toString()
        << "\n[WM]\nactiveFont=" << bold.toString() << "\n";
    return 0;
}

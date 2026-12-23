/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "uses.h"

#include <KShell>

#include <QFileInfo>
#include <QMimeDatabase>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace Uses
{
namespace
{
const QString Scheme = u"x-scheme-handler/"_s;

struct Name {
    const char *type;
    const char *label;
    bool rare = false;
};
using Names = std::initializer_list<Name>;
constexpr bool Rare = true;

// (what this computer's database does not know is left out; two names of one type are one)
QList<Type> typesOf(Names names)
{
    QList<Type> types;
    for (const auto &[name, label, rare] : names) {
        const QString type = canonical(QString::fromLatin1(name));
        const bool known = std::ranges::any_of(types, [&type](const Type &other) {
            return other.name == type;
        });
        if (!type.isEmpty() && !known) {
            types.append({type, QString::fromLatin1(label), rare});
        }
    }
    return types;
}
}

QString canonical(const QString &type)
{
    if (type.startsWith(Scheme)) {
        return type;
    }
    const QMimeType found = QMimeDatabase().mimeTypeForName(type);
    return found.isValid() ? found.name() : QString();
}

// The types are those of KDE's page (plasma-workspace, kcms/componentchooser), plus GIF and TIFF for the pictures, the
// best known first: it is the order they are named in.
const QList<Use> &all()
{
    static const QList<Use> uses{
        {.id = u"browser"_s,
         .types = typesOf({{"x-scheme-handler/https", "https"}, {"x-scheme-handler/http", "http"}}),
         .followers = typesOf({{"text/html", "HTML"}, {"application/xhtml+xml", "XHTML"}}),
         .categories = {u"WebBrowser"_s},
         .words = u"browser"_s},
        {.id = u"mail"_s, .types = typesOf({{"x-scheme-handler/mailto", "mailto"}}), .categories = {u"Email"_s}, .words = u"email"_s},
        {.id = u"pictures"_s,
         .types = typesOf({{"image/jpeg", "JPEG"},
                           {"image/png", "PNG"},
                           {"image/webp", "WebP"},
                           {"image/gif", "GIF"},
                           {"image/heif", "HEIF"},
                           {"image/avif", "AVIF"},
                           {"image/tiff", "TIFF"},
                           {"image/bmp", "BMP"},
                           {"image/x-icns", "ICNS", Rare}}),
         .followers = typesOf({{"image/svg+xml", "SVG"}, {"image/svg+xml-compressed", "SVG"}, {"image/jxl", "JPEG XL"}, {"image/vnd.microsoft.icon", "ICO"}}),
         .categories = {u"Viewer"_s, u"Photography"_s},
         .mime = u"image/jpeg"_s},
        {.id = u"music"_s,
         .types = typesOf({{"audio/mpeg", "MP3"},
                           {"audio/mp4", "M4A"},
                           {"audio/x-flac", "FLAC"},
                           {"audio/ogg", "OGG"},
                           {"audio/x-vorbis+ogg", "OGG"},
                           {"audio/vorbis", "OGG"},
                           {"audio/x-vorbis", "OGG"},
                           {"audio/x-wav", "WAV"},
                           {"audio/aac", "AAC"},
                           {"audio/x-ms-wma", "WMA"},
                           {"audio/x-mp3", "MP3"},
                           {"audio/x-oggflac", "FLAC"},
                           {"audio/x-speex", "Speex", Rare},
                           {"audio/x-musepack", "Musepack", Rare},
                           {"audio/vnd.rn-realaudio", "RealAudio", Rare},
                           {"audio/x-pn-realaudio", "RealAudio", Rare},
                           {"audio/x-mpegurl", "M3U"},
                           {"audio/mpegurl", "M3U"},
                           {"audio/x-scpls", "PLS", Rare}}),
         .followers = typesOf({{"audio/x-opus+ogg", "Opus"}, {"audio/x-matroska", "MKA"}, {"audio/x-aiff", "AIFF"}, {"audio/flac", "FLAC"}}),
         .categories = {u"Audio"_s, u"Player"_s, u"Music"_s},
         .notCategories = {u"AudioVideoEditing"_s, u"WebBrowser"_s},
         .mime = u"audio/mpeg"_s},
        {.id = u"video"_s,
         .types = typesOf({{"video/mp4", "MP4"},
                           {"video/x-matroska", "MKV"},
                           {"application/x-matroska", "MKV"},
                           {"video/webm", "WebM"},
                           {"video/x-msvideo", "AVI"},
                           {"video/avi", "AVI"},
                           {"video/x-avi", "AVI"},
                           {"video/msvideo", "AVI"},
                           {"video/divx", "AVI"},
                           {"video/vnd.divx", "AVI"},
                           {"video/quicktime", "MOV"},
                           {"video/mpeg", "MPEG"},
                           {"video/x-mpeg2", "MPEG"},
                           {"video/x-ms-wmv", "WMV"},
                           {"video/x-ms-asf", "WMV"},
                           {"video/x-ms-wmx", "WMV"},
                           {"video/x-flv", "FLV"},
                           {"video/flv", "FLV"},
                           {"video/x-m4v", "M4V"},
                           {"video/mp4v-es", "MP4"},
                           {"video/3gpp", "3GP"},
                           {"video/3gp", "3GP"},
                           {"video/3gpp2", "3GP"},
                           {"video/ogg", "OGV"},
                           {"video/x-theora+ogg", "OGV"},
                           {"video/x-theora", "OGV"},
                           {"video/mp2t", "MTS"},
                           {"video/dv", "DV", Rare},
                           {"video/x-ogm+ogg", "OGM", Rare},
                           {"video/x-ogm", "OGM", Rare},
                           {"video/vnd.mpegurl", "M4U", Rare},
                           {"video/vnd.rn-realvideo", "RealVideo", Rare},
                           {"video/fli", "FLI", Rare}}),
         .categories = {u"Video"_s, u"Player"_s, u"TV"_s},
         .notCategories = {u"AudioVideoEditing"_s, u"WebBrowser"_s},
         .mime = u"video/mp4"_s},
        {.id = u"pdf"_s, .types = typesOf({{"application/pdf", "PDF"}}), .categories = {u"Viewer"_s}, .mime = u"application/pdf"_s},
        {.id = u"text"_s,
         .types = typesOf({{"text/plain", "TXT"},
                           {"text/markdown", "Markdown"},
                           {"application/json", "JSON"},
                           {"application/x-yaml", "YAML"},
                           {"application/x-docbook+xml", "DocBook", Rare},
                           {"text/x-cmake", "CMake", Rare}}),
         .categories = {u"TextEditor"_s},
         .mime = u"text/plain"_s},
        {.id = u"files"_s, .types = typesOf({{"inode/directory", ""}}), .categories = {u"FileManager"_s}, .words = u"file manager"_s},
        {.id = u"terminal"_s, .categories = {u"TerminalEmulator"_s}, .words = u"terminal"_s},
    };
    return uses;
}

const Use *find(const QString &id)
{
    const auto &uses = all();
    const auto found = std::ranges::find(uses, id, &Use::id);
    return found == uses.end() ? nullptr : &*found;
}

bool supports(const KService::Ptr &service, const QString &type)
{
    if (type.startsWith(Scheme)) {
        return service->mimeTypes().contains(type) || service->schemeHandlers().contains(type.mid(Scheme.size()));
    }
    const QMimeDatabase db;
    const QMimeType wanted = db.mimeTypeForName(type);
    const QStringList declared = service->mimeTypes();
    return std::ranges::any_of(declared, [&](const QString &name) {
        // (every file is a kind of this one: who declares it does not open them all)
        if (name == "application/octet-stream"_L1) {
            return type == name;
        }
        return name == type || (wanted.isValid() && wanted.inherits(name));
    });
}

namespace
{
// what a launcher starts, as it is written there
QString command(const KService::Ptr &service)
{
    QStringList words = KShell::splitArgs(service->exec());
    if (!words.isEmpty() && QFileInfo(words.constFirst()).fileName() == "env"_L1) {
        words.removeFirst();
        while (!words.isEmpty() && (words.constFirst().contains(u'=') || words.constFirst().startsWith(u'-'))) {
            words.removeFirst();
        }
    }
    return words.isEmpty() ? QString() : words.constFirst();
}

// (two of the same name may be installed, one in /opt and one of the system)
bool sameProgram(const KService::Ptr &a, const KService::Ptr &b)
{
    const QString one = command(a), other = command(b);
    if (program(a) != program(b) || one == other) {
        return program(a) == program(b);
    }
    const auto file = [](const QString &command) {
        return QFileInfo(QStandardPaths::findExecutable(command)).canonicalFilePath();
    };
    return !file(one).isEmpty() && file(one) == file(other);
}
}

QString program(const KService::Ptr &service)
{
    if (const QString flatpak = service->property<QString>(u"X-Flatpak"_s); !flatpak.isEmpty()) {
        return flatpak;
    }
    return QFileInfo(command(service)).fileName();
}

QString origin(const KService::Ptr &service)
{
    const QString path = service->entryPath();
    if (!service->property<QString>(u"X-Flatpak"_s).isEmpty() || path.contains("/flatpak/"_L1)) {
        return u"flatpak"_s;
    }
    if (!service->property<QString>(u"X-SnapInstanceName"_s).isEmpty() || path.contains("/snapd/"_L1)) {
        return u"snap"_s;
    }
    return path.startsWith(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u'/') ? u"user"_s : QString();
}

QString nameOfGone(const QString &id)
{
    QString name = id;
    if (name.endsWith(".desktop"_L1)) {
        name.chop(8);
    }
    // (a name turned around, as "org.kde.kate")
    if (name.count(u'.') >= 2) {
        name = name.section(u'.', -1);
    }
    return name;
}

QString App::id() const
{
    return shown->storageId();
}

bool App::has(const KService::Ptr &service) const
{
    return service && std::ranges::any_of(faces, [&service](const KService::Ptr &face) {
        return face->storageId() == service->storageId();
    });
}

KService::Ptr App::faceFor(const QString &type) const
{
    const auto found = std::ranges::find_if(faces, [&type](const KService::Ptr &face) {
        return supports(face, type);
    });
    return found == faces.end() ? KService::Ptr() : *found;
}

QList<App> apps(const KService::List &services)
{
    QList<App> apps;
    KService::List hidden;
    for (const KService::Ptr &service : services) {
        if (!service->isApplication() || service->exec().isEmpty()) {
            continue;
        }
        if (service->noDisplay()) {
            hidden.append(service);
        } else {
            apps.append({.shown = service, .faces = {service}});
        }
    }
    for (const KService::Ptr &service : std::as_const(hidden)) {
        const auto same = std::ranges::find_if(apps, [&](const App &app) {
            return app.shown->name() == service->name() && sameProgram(app.shown, service);
        });
        if (same != apps.end()) {
            same->faces.append(service);
        } else {
            apps.append({.shown = service, .faces = {service}, .hidden = true});
        }
    }
    return apps;
}

bool madeFor(const App &app, const Use &use)
{
    const QStringList categories = app.shown->categories();
    const auto in = [&categories](const QString &category) {
        return categories.contains(category);
    };
    return std::ranges::any_of(use.categories, in) && std::ranges::none_of(use.notCategories, in);
}
}

// ============================================================================
// ملف التنفيذ الخاص بخدمة التصدير (ExportService.cpp)
// مسؤول عن العمليات المنطقية والملفاتية لعملية التصدير:
//   1. تنظيف وتوحيد أسماء الملفات وامتداداتها.
//   2. بناء المسار الكامل للملف الناتج.
//   3. كتابة ملفات البيانات (Excel .xls أو CSV بترميز UTF-8 مع BOM) بأمان
//      باستخدام QSaveFile لتجنب تلف الملفات في حال حدوث خطأ أثناء الكتابة.
//   4. إنشاء سجل تصدير (ExportRecord) لتوثيق العملية في سجل الجلسة.
// ============================================================================

#include "ExportService.h"

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>

namespace phy104 {

// دوال مساعدة خاصة بهذا الملف فقط (Internal Linkage)
namespace {

// توحيد صيغة امتداد الملف: إزالة المسافات الزائدة والتأكد من أنه يبدأ بنقطة (.)
QString normalizedExtension(QString extension) {
    extension = extension.trimmed();
    if (!extension.startsWith('.')) extension.prepend('.');
    return extension;
}

// دالة مساعدة لتخزين رسالة الخطأ في المؤشر الممرر (إن لم يكن nullptr)
void setError(QString* error, const QString& message) {
    if (error) *error = message;
}

} // namespace

// ============================================================================
// استخراج اسم الملف الأساسي بدون مسار المجلد وبدون امتداد (File Stem)
// يستخدم الاسم الاحتياطي (fallbackName) إذا كان الاسم المطلوب فارغاً
// ============================================================================
QString ExportService::fileStem(const QString& requestedName, const QString& fallbackName) {
    // دالة داخلية لاستخراج اسم الملف فقط بعد توحيد فواصل المسارات
    auto baseName = [](const QString& name) {
        return QFileInfo(QDir::fromNativeSeparators(name.trimmed())).fileName();
    };

    // دالة داخلية لحذف الامتدادات المعروفة (xlsx, xls, csv, pdf) دون حساسية لحالة الأحرف
    const auto stripKnownSuffix = [](QString name) {
        for (const QString& suffix : {QStringLiteral(".xlsx"), QStringLiteral(".xls"), QStringLiteral(".csv"), QStringLiteral(".pdf"), QStringLiteral(".md")}) {
            if (name.endsWith(suffix, Qt::CaseInsensitive)) {
                name.chop(suffix.size());
                break;
            }
        }
        return name;
    };

    // محاولة استخراج الاسم من النص الذي أدخله المستخدم، والرجوع للاسم الافتراضي إذا كان فارغاً
    QString name = stripKnownSuffix(baseName(requestedName));
    if (name.isEmpty()) name = stripKnownSuffix(baseName(fallbackName));
    return name;
}

// ============================================================================
// بناء المسار الكامل والنهائي للملف الناتج بدمج المجلد والاسم الأساسي والامتداد الموحد
// ============================================================================
QString ExportService::outputPath(const QString& directory, const QString& requestedName,
                                 const QString& fallbackName, const QString& extension) {
    const QString suffix = normalizedExtension(extension);
    return QDir(directory).filePath(fileStem(requestedName, fallbackName) + suffix);
}

// ============================================================================
// كتابة ملف السلسلة (Excel أو CSV) على القرص الصلب بشكل آمن (Atomic Write)
// ============================================================================
bool ExportService::writeSeriesFile(const QString& path, const SessionLog& log, const DataSeries& series,
                                    SeriesExportFormat format, const ExportOptions& options, QString* error) {
    // تصفير رسالة الخطأ السابقة في بداية العملية
    setError(error, QString());

    // تجهيز محتوى الملف كبايتات (QByteArray) حسب الصيغة المطلوبة
    QByteArray contents;
    if (format == SeriesExportFormat::Workbook) {
        // بناء ملف Excel كـ vector من البايتات وتحويله إلى QByteArray
        const std::vector<std::uint8_t> workbook = DataExport::buildWorkbook(log, series, options);
        contents = QByteArray(reinterpret_cast<const char*>(workbook.data()), static_cast<qsizetype>(workbook.size()));
    } else {
        // تحويل السلسلة إلى نص CSV بصيغة UTF-8
        contents = QByteArray::fromStdString(DataExport::toCsv(series));
        // إضافة علامة ترتيب البايتات (UTF-8 BOM) في بداية الملف
        // حتى يتعرف برنامج Excel على الرموز اليونانية (مثل θ, λ, σ) والأحرف السفلية بشكل صحيح
        contents.prepend("\xEF\xBB\xBF", 3);
    }

    // التأكد من وجود مجلد الحفظ، وإنشائه تلقائياً مع كافة المجلدات الأب إذا لم يكن موجوداً
    const QFileInfo info(path);
    if (!QDir().mkpath(info.absolutePath())) {
        setError(error, QString(" ") + info.absolutePath());
        return false;
    }

    // استخدام QSaveFile للكتابة الآمنة: يكتب البيانات في ملف مؤقت أولاً،
    // ولا يستبدل الملف الأصلي إلا بعد نجاح عملية الحفظ بالكامل (commit)
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(error, QString(" ") + path + QString(" ") + file.errorString());
        return false;
    }
    // التحقق من كتابة كامل حجم البيانات وإتمام عملية الاعتماد (commit)
    if (file.write(contents) != contents.size() || !file.commit()) {
        const QString reason = file.errorString();
        file.cancelWriting(); // إلغاء الكتابة وحذف الملف المؤقت عند الفشل
        setError(error, QString(" ") + path + (reason.isEmpty() ? QString() : QString(" ") + reason));
        return false;
    }
    return true;
}

// ============================================================================
// كتابة ملف Markdown (تصدير ملاحظات الجلسة .md) بترميز UTF-8 وكتابة ذرية
// ============================================================================
bool ExportService::writeMarkdownFile(const QString& path, const QString& markdown, QString* error) {
    setError(error, QString());

    const QFileInfo info(path);
    if (!QDir().mkpath(info.absolutePath())) {
        setError(error, QString(" ") + info.absolutePath());
        return false;
    }

    const QByteArray contents = markdown.toUtf8();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(error, QString(" ") + path + QString(" ") + file.errorString());
        return false;
    }
    if (file.write(contents) != contents.size() || !file.commit()) {
        const QString reason = file.errorString();
        file.cancelWriting();
        setError(error, QString(" ") + path + (reason.isEmpty() ? QString() : QString(" ") + reason));
        return false;
    }
    return true;
}

// ============================================================================
// إنشاء كائن سجل التصدير (ExportRecord) لتوثيق العملية في واجهة "آخر تصدير" والسجل
// ============================================================================
ExportRecord ExportService::makeRecord(const QString& path, const QString& format, const std::string& series,
                                       int rows, int columns) {
    ExportRecord record;
    record.path = path.toStdString();
    record.format = format.toStdString();
    record.series = series;
    // تسجيل التاريخ والوقت الحاليين بصيغة مقروءة (مثال: "25 Dec 2026 · 17:24")
    record.when = QDateTime::currentDateTime().toString("dd MMM yyyy · HH:mm").toStdString();
    record.rows = rows;
    record.columns = columns;
    return record;
}

} // namespace phy104

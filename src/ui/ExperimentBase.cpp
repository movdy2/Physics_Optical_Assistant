// =============================================================================
// ExperimentBase: الكلاس "الأب" لكل صفحات التجارب.
// فيه الحاجات المشتركة: ربط حقول الإدخال، حفظ واسترجاع الحالة، التحقق من الإدخال،
// الأزرار، لوحة النتائج، تشغيل وإيقاف الحركة، وإرسال النتيجة للملاحظات.
//
// ---- قاموس سريع لرموز C++ اللي هتقابلك ----
//   #include "x.h"      هات تعريفات من ملف تاني. "" ملف من المشروع ، <> من مكتبة
//   A::B                B اللي جوه A (كلاس أو namespace)
//   obj.f()             نادي دالة على object
//   ptr->f()            نفس الكلام بس ptr مؤشر (pointer)
//   T* p                p مؤشر: شايل عنوان object ، و nullptr معناها مش مشاور على حاجة
//   T& x                reference: اسم تاني لنفس الـ object (من غير نسخ)
//   const               ممنوع التعديل
//   auto                الـ compiler يستنتج النوع لوحده
//   for (X x : list)    لف على كل عنصر في list
//   a ? b : c           لو a صح خد b وإلا c
//   [x](int n) { }      lambda: دالة صغيرة من غير اسم ، x متغير من بره بتستخدمه
//   [&]                 استخدم متغيرات بره بالـ reference ، [this] الـ object الحالي
//   QList<T>            < > معناها القايمة دي عناصرها من النوع T (template)
//   connect(a, sig, b, f)   لما a يطلق signal نفّذ f (نظام Qt)
//   emit x->sig()       أطلق signal
// =============================================================================
#include "ExperimentBase.h"
#include "SliderRanges.h"

#include "AppContext.h"
#include "Components.h"
#include "LanguageManager.h"
#include "Plots.h"
#include "ThemeManager.h"
#include "data/Preferences.h"

// مكتبات Qt
#include <QCheckBox>
#include <QComboBox>
#include <QDebug>
#include <QEvent>
#include <QHBoxLayout>
#include <QLayoutItem>
#include <QLabel>
#include <QList>
#include <QPushButton>
#include <QSet>
#include <QStyle>
#include <QSlider>
#include <QScrollArea>
#include <QSizePolicy>
#include <QSpacerItem>
#include <QStyle>
#include <QStringList>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

// namespace: "عيلة" للأسماء عشان ماتتخانقش مع أسماء في مكتبات تانية
namespace phy104 {

// دالة اختصار: بتحول std::string (نص C++) لـ QString (نص Qt).
// const std::string& = خد النص من غير نسخ ومن غير تعديل.
QString q(const std::string& s) { return QString::fromStdString(s); }

// namespace من غير اسم: اللي جواه خاص بالملف ده بس
namespace {
// enum class: نوع جديد قيمه محددة. struct: مجموعة بيانات مع بعض.
enum class StatefulKind { Mode, Combo, Check, Slider, Tab };
struct StatefulControl { QWidget* widget; QString key; StatefulKind kind; };

// A control is persisted under `control/<type>/<persistentStateKey>`, and only when the page
// gave it that key (labeled() and the pages themselves set it). Object names,
// accessible names and the order of the controls are not stable: they change with the layout,
// with the interface language and whenever a control is added, so they are never used as keys.
// (بالعربي: العنصر بيتحفظ بس لو الصفحة ادته مفتاح ثابت persistentStateKey)
//
// الدالة بترجع قايمة بكل عناصر التحكم اللي محتاجة تتحفظ جوه الصفحة root.
QList<StatefulControl> statefulControls(const QWidget* root) {
    QList<StatefulControl> controls;
    // QSet: مجموعة من غير تكرار، عشان نكشف المفاتيح المكررة
    QSet<QString> used;
    // findChildren<QWidget*>() بترجع كل العناصر اللي جوه الصفحة على أي عمق
    for (QWidget* widget : root->findChildren<QWidget*>()) {
        StatefulKind kind;
        QString type;
        // qobject_cast<X*>(w): لو w فعلًا من النوع X بترجع مؤشر ليه، وإلا nullptr (يعني false)
        if (qobject_cast<ModeTabs*>(widget)) { kind = StatefulKind::Mode; type = QStringLiteral("mode"); }
        else if (qobject_cast<QTabWidget*>(widget)) { kind = StatefulKind::Tab; type = QStringLiteral("tab"); }
        else if (qobject_cast<QComboBox*>(widget)) { kind = StatefulKind::Combo; type = QStringLiteral("combo"); }
        else if (qobject_cast<QCheckBox*>(widget)) { kind = StatefulKind::Check; type = QStringLiteral("check"); }
        else if (qobject_cast<QSlider*>(widget)) { kind = StatefulKind::Slider; type = QStringLiteral("slider"); }
        // continue: سيب العنصر ده وروح للي بعده
        else continue;

        // property: قيمة متعلقة على العنصر باسم. trimmed بتشيل المسافات من الأطراف
        const QString id = widget->property("persistentStateKey").toString().trimmed();
        if (id.isEmpty()) continue;                       // no stable key: the page does not persist it
        // %1 و %2 أماكن فاضية بتتملى بـ arg
        const QString key = QStringLiteral("control/%1/%2").arg(type, id);
        if (used.contains(key)) {
            qWarning("ExperimentBase: two %s controls share the persistentStateKey \"%s\"; only the first is persisted",
                     qPrintable(type), qPrintable(id));
            continue;
        }
        used.insert(key);
        // {a, b, c} بتعمل StatefulControl جديد بالقيم دي بالترتيب
        controls.push_back({widget, key, kind});
    }
    return controls;
}

/// Spread spare height between visible result sections so the Results panel does not end in an empty gutter.
/// The stretch gaps track show/hide changes, so a hidden register or notice never leaves a phantom gap.
// (بالعربي: كلاس بيوزع المساحة الفاضية بالتساوي بين أقسام لوحة النتائج)
// ": public QObject" يعني وارث من QObject ، و final يعني محدش يورث منه
class ResultPanelContentSpacing final : public QObject {
public:
    // constructor: بيتنفذ وقت إنشاء الـ object.
    // اللي بعد ":" هو initializer list: قيم أولية للمتغيرات.
    // explicit: يمنع التحويل التلقائي من Panel* للكلاس ده
    explicit ResultPanelContentSpacing(Panel* panel)
        : QObject(panel), m_layout(panel ? panel->body() : nullptr), m_refreshTimer(new QTimer(this)) {
        // SingleShot: التايمر يشتغل مرة واحدة بس
        m_refreshTimer->setSingleShot(true);
        QObject::connect(m_refreshTimer, &QTimer::timeout, this, [this] { distributeAvailableHeight(); });

        if (m_layout) {
            for (int index = 0; index < m_layout->count(); ++index) {
                if (QWidget* widget = m_layout->itemAt(index)->widget()) {
                    m_widgets.push_back(widget);
                    // eventFilter: نراقب أحداث العنصر ده
                    widget->installEventFilter(this);
                }
            }
            scheduleRefresh();
        }
    }

// protected: متاح للكلاس ده وللي يورث منه. override: بنعيد تعريف دالة من الأب
protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        QWidget* widget = qobject_cast<QWidget*>(watched);
        // && يعني "و" ، || يعني "أو". لو عنصر متراقب ظهر أو استخبى نعيد التوزيع
        if (widget && m_widgets.contains(widget) &&
            (event->type() == QEvent::Show || event->type() == QEvent::Hide)) {
            scheduleRefresh();
        }
        return QObject::eventFilter(watched, event);
    }

// private: للكلاس نفسه بس
private:
    // start(0): نفذ بعد ما Qt يخلص اللي في إيده، فكذا حدث ورا بعض = تحديث واحد
    void scheduleRefresh() {
        if (m_refreshTimer && !m_refreshTimer->isActive()) m_refreshTimer->start(0);
    }

    void distributeAvailableHeight() {
        if (!m_layout) return;

        // Remove only the stretch items this helper inserted; any content spacer owned by a page is preserved.
        // (بنلف من الآخر للأول عشان الحذف مايلخبطش أرقام العناصر)
        for (int index = m_layout->count() - 1; index >= 0; --index) {
            QLayoutItem* item = m_layout->itemAt(index);
            // takeAt بتشيله من الـ layout ، و delete بتمسحه من الذاكرة
            if (item && item->spacerItem() && m_stretches.contains(item->spacerItem()))
                delete m_layout->takeAt(index);
        }
        m_stretches.clear();

        QList<QWidget*> visibleWidgets;
        for (QWidget* widget : m_widgets)
            if (widget && !widget->isHidden()) visibleWidgets.push_back(widget);

        // Insert one equal stretch between each pair of visible sections. There is deliberately
        // no trailing stretch: the final visible result reaches the bottom of the panel body.
        // (مثال: 4 عناصر ظاهرة = 3 فواصل. بنبدأ من index رقم 4-2=2 وننزل لـ 0)
        for (qsizetype index = visibleWidgets.size() - 2; index >= 0; --index) {
            const int layoutIndex = m_layout->indexOf(visibleWidgets[index]);
            if (layoutIndex < 0) continue;
            m_layout->insertStretch(layoutIndex + 1, 1);
            if (QLayoutItem* item = m_layout->itemAt(layoutIndex + 1))
                if (QSpacerItem* spacer = item->spacerItem()) m_stretches.push_back(spacer);
        }
        // أعد حساب أماكن العناصر
        m_layout->invalidate();
        m_layout->activate();
    }

    // متغيرات الكلاس (m_ اختصار member)
    QVBoxLayout* m_layout = nullptr;
    QTimer* m_refreshTimer = nullptr;
    QList<QWidget*> m_widgets;
    QList<QSpacerItem*> m_stretches;
};

/// A row-wrapping layout for the secondary experiment actions. Each button keeps its full
/// label width; when the controls column is too narrow for one row, the overflowing buttons
/// continue on the next line instead of being squeezed until their text clips — the failure
/// mode of the old fixed Expanding row, worst in Arabic where the labels run long.
/// Direction-aware: in RTL the row fills from the right edge, like every Qt layout.
class WrappingRowLayout final : public QLayout {
public:
    WrappingRowLayout(int spacing, QWidget* parent = nullptr) : QLayout(parent), m_spacing(spacing) {
        setContentsMargins(0, 0, 0, 0);
    }

    void addItem(QLayoutItem* item) override { m_items.append(item); }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int count() const override { return int(m_items.count()); }
    QLayoutItem* itemAt(int index) const override { return m_items.value(index); }
    QLayoutItem* takeAt(int index) override {
        return index >= 0 && index < m_items.count() ? m_items.takeAt(index) : nullptr;
    }

    int heightForWidth(int width) const override { return arrangedHeight(width); }

    QSize sizeHint() const override {
        int width = contentsMargins().left() + contentsMargins().right();
        int height = 0;
        bool first = true;
        for (QLayoutItem* item : m_items) {
            if (item->isEmpty()) continue;
            const QSize itemSize = item->sizeHint();
            width += itemSize.width() + (first ? 0 : m_spacing);
            first = false;
            height = qMax(height, itemSize.height());
        }
        return QSize(width, height + contentsMargins().top() + contentsMargins().bottom());
    }

    QSize minimumSize() const override { return sizeHint(); }

    void setGeometry(const QRect& rect) override {
        QLayout::setGeometry(rect);
        arrange(rect);
    }

private:
    // Total height when the items wrap inside `width` (the heightForWidth query). The wrap
    // points are direction-independent, so the height is the same in LTR and RTL.
    int arrangedHeight(int width) const {
        const int left = contentsMargins().left();
        const int right = width - contentsMargins().right();
        int x = left;
        int y = 0;
        int lineHeight = 0;
        for (QLayoutItem* item : m_items) {
            if (item->isEmpty()) continue;
            const QSize itemSize = item->sizeHint();
            if (x > left && x + itemSize.width() > right) {
                x = left;
                y += lineHeight + m_spacing;
                lineHeight = 0;
            }
            x += itemSize.width() + m_spacing;
            lineHeight = qMax(lineHeight, itemSize.height());
        }
        return y + lineHeight + contentsMargins().top() + contentsMargins().bottom();
    }

    // Place every item inside `rect`, wrapping to a new line when the row runs out.
    void arrange(const QRect& rect) const {
        // A layout has no direction of its own: the host widget carries the window's, so an
        // Arabic (RTL) window fills this row from the right edge like every other layout here.
        const QWidget* host = parentWidget();
        const bool rtl = host && host->layoutDirection() == Qt::RightToLeft;
        const int left = rect.x() + contentsMargins().left();
        const int right = rect.right() - contentsMargins().right();
        int x = rtl ? right : left;
        int y = rect.y() + contentsMargins().top();
        int lineHeight = 0;
        for (QLayoutItem* item : m_items) {
            if (item->isEmpty()) continue;
            const QSize itemSize = item->sizeHint();
            const bool fits = rtl ? (x - itemSize.width() >= left) : (x + itemSize.width() <= right);
            if (!fits && lineHeight > 0) {
                x = rtl ? right : left;
                y += lineHeight + m_spacing;
                lineHeight = 0;
            }
            const int itemX = rtl ? x - itemSize.width() : x;
            item->setGeometry(QRect(itemX, y, itemSize.width(), itemSize.height()));
            x = rtl ? itemX - m_spacing : itemX + itemSize.width() + m_spacing;
            lineHeight = qMax(lineHeight, itemSize.height());
        }
    }

    int m_spacing = 0;
    QList<QLayoutItem*> m_items;
};
}

// ============================================================================ ExperimentBase (shared)
// ExperimentBase::ExperimentBase = الـ constructor (نفس اسم الكلاس).
// : BasePage(...) بينادي constructor الأب الأول.
ExperimentBase::ExperimentBase(const QString& title, const QString& subtitle, const QString& experiment,
                               AppContext* ctx, QWidget* parent)
    : BasePage(title, subtitle, ctx, parent), m_experiment(experiment) {
    // A page the student has opened keeps text that apply() assembles from several pieces (register
    // lines, chart legends side by side with their numbers). The generic language walk cannot rebuild
    // those, so such a page recalculates itself after a language change. A page that was never shown
    // holds only the constructor text, which the walk translates; recalculating it would publish
    // default values as if a run had produced them. record = false, so the saved runs do not grow,
    // and an invalid field keeps the last valid diagram, exactly as an ordinary recalculation does.
    // (بالعربي: لما اللغة تتغير، الصفحة اللي اتفتحت قبل كده تحسب تاني من غير ما تسجل run)
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, [this] {
        if (m_stateRestored) apply(false);
    });
}

// bind: بتربط حقل إدخال باسم (id)، ولو مطلوب تضيفله slider
void ExperimentBase::bind(const QString& id, UnitField* field, bool attachGenericSlider) {
    // The physics field id is also its stable QObject name. Tests, accessibility tooling, and
    // host-page integration can then find bound inputs without depending on construction order.
    if (field->objectName().isEmpty() || field->objectName() == QStringLiteral("field"))
        field->setObjectName(id);
    // One place decides whether a numeric input gets the shared generic slider. A page with a
    // domain-specific slider keeps the field binding for validation/state but opts out of a duplicate.
    if (attachGenericSlider) {
        // if (const auto spec = ...): عرّف spec وادخل بس لو ليها قيمة.
        // spec غالبًا optional، فبنوصل لمحتواه بـ ->
        if (const auto spec = sliderSpecFor(id))
            field->setSlider(spec->minimum, spec->maximum, spec->step, spec->decimals);
    }
    // Binding = {الاسم، الحقل، آخر قيمة صحيحة = 0، هل في قيمة صحيحة = false}
    m_bindings.push_back({id, field, 0, false});
}

// بتدور على Binding بالاسم وترجع مؤشر ليه، أو nullptr. &b معناها "عنوان b"
ExperimentBase::Binding* ExperimentBase::find(const QString& id) {
    for (Binding& b : m_bindings) if (b.id == id) return &b;
    return nullptr;
}

// ---------------------------- حفظ الحالة ----------------------------
// const بعد القوس: الدالة مابتغيرش حاجة في الـ object
bool ExperimentBase::saveState(IPreferences& settings) const {
    const QString group = QStringLiteral("ui/experimentState/%1").arg(m_experiment);
    // The version, every bound field and every control are one transaction: one commit for the
    // page instead of one per key, and a page is never left half-saved.
    // (transaction: يا كله يتحفظ يا مفيش حاجة)
    const auto transaction = settings.transaction();
    settings.beginGroup(group);
    settings.setValue(QStringLiteral("stateVersion"), kStateVersion);
    for (const Binding& b : m_bindings) {
        bool ok = false;
        // &ok: بنبعت عنوان المتغير عشان الدالة تكتب فيه هل القراءة نجحت
        const double v = b.field->value(&ok);
        if (ok) settings.setValue(b.id, v);
    }
    for (const StatefulControl& control : statefulControls(this)) {
        // switch: اختار الكود حسب النوع ، break: اخرج من الـ switch
        switch (control.kind) {
        case StatefulKind::Mode:
            settings.setValue(control.key, qobject_cast<ModeTabs*>(control.widget)->current());
            break;
        case StatefulKind::Combo:
            settings.setValue(control.key, qobject_cast<QComboBox*>(control.widget)->currentIndex());
            break;
        case StatefulKind::Check:
            settings.setValue(control.key, qobject_cast<QCheckBox*>(control.widget)->isChecked());
            break;
        case StatefulKind::Slider:
            settings.setValue(control.key, qobject_cast<QSlider*>(control.widget)->value());
            break;
        case StatefulKind::Tab:
            settings.setValue(control.key, qobject_cast<QTabWidget*>(control.widget)->currentIndex());
            break;
        }
    }
    settings.endGroup();
    return transaction->commit();   // the caller decides whether a lost write is worth reporting
}

// بترجع أسماء كل المفاتيح اللي بتتحفظ. << معناها "ضيف للقايمة"
QStringList ExperimentBase::stateKeys() const {
    QStringList keys{QStringLiteral("stateVersion")};
    for (const Binding& b : m_bindings) keys << b.id;
    for (const StatefulControl& control : statefulControls(this)) keys << control.key;
    return keys;
}

// ---------------------------- استرجاع الحالة ----------------------------
void ExperimentBase::restoreState(IPreferences& settings) {
    // مرة واحدة بس
    if (m_stateRestored) return;
    const QString group = QStringLiteral("ui/experimentState/%1").arg(m_experiment);
    // لو التجربة كان ليها اسم قديم، نقرا من مكانه كمان
    const QString legacyGroup = m_legacyStateExperiment.isEmpty()
        ? QString() : QStringLiteral("ui/experimentState/%1").arg(m_legacyStateExperiment);
    settings.beginGroup(group);
    // lambda: اقرا المفتاح من المكان الجديد، ولو مش موجود جرب القديم وارجع للجديد
    const auto storedValue = [&settings, &group, &legacyGroup](const QString& key) {
        // QVariant: صندوق يشيل أي نوع قيمة. isValid = فيه قيمة
        QVariant stored = settings.value(key);
        if (stored.isValid() || legacyGroup.isEmpty()) return stored;
        settings.endGroup();
        settings.beginGroup(legacyGroup);
        stored = settings.value(key);
        settings.endGroup();
        settings.beginGroup(group);
        return stored;
    };
    bool restoredAny = false;
    // الأول: قيم الحقول
    for (Binding& b : m_bindings) {
        const QVariant stored = storedValue(b.id);
        if (!stored.isValid()) continue;
        b.field->setValue(stored.toDouble(), b.field->decimals());
        restoredAny = true;
    }

    // Controls are read back only from state written with the current layout. Older state keyed
    // them by name and position (`control/<type>/<name or "unnamed">/<index>`), which points at
    // whichever control sits in that position now, so it is ignored and the controls keep their
    // defaults. Bound fields have always used stable ids and are restored from every version.
    const QVariant storedVersion = storedValue(QStringLiteral("stateVersion"));
    const bool controlsRestorable = storedVersion.isValid() && storedVersion.toInt() == kStateVersion;
    // لو الإصدار قديم نستخدم قايمة فاضية {}
    const auto controls = controlsRestorable ? statefulControls(this) : QList<StatefulControl>{};
    // Restore sliders first; their value handlers may select a Custom combo entry.
    // Restore combo indices afterward so the user's explicitly saved preset is retained.
    // (الترتيب مهم: sliders ثم combo/check ثم mode ثم tab)
    for (const StatefulControl& control : controls) {
        if (control.kind == StatefulKind::Slider) {
            auto* slider = qobject_cast<QSlider*>(control.widget);
            const QVariant stored = storedValue(control.key);
            if (stored.isValid()) {
                slider->setValue(stored.toInt());
                restoredAny = true;
            }
        }
    }
    for (const StatefulControl& control : controls) {
        if (control.kind == StatefulKind::Combo) {
            auto* combo = qobject_cast<QComboBox*>(control.widget);
            const QVariant stored = storedValue(control.key);
            if (!stored.isValid()) continue;
            const int index = stored.toInt();
            // نتأكد إن الرقم المحفوظ لسه موجود في القايمة
            if (index >= 0 && index < combo->count()) {
                combo->setCurrentIndex(index);
                restoredAny = true;
            }
        } else if (control.kind == StatefulKind::Check) {
            auto* check = qobject_cast<QCheckBox*>(control.widget);
            const QVariant stored = storedValue(control.key);
            if (stored.isValid()) {
                check->setChecked(stored.toBool());
                restoredAny = true;
            }
        }
    }
    for (const StatefulControl& control : controls) {
        if (control.kind != StatefulKind::Mode) continue;
        auto* tabs = qobject_cast<ModeTabs*>(control.widget);
        const QVariant stored = storedValue(control.key);
        if (!stored.isValid()) continue;
        const int index = stored.toInt();
        // عدد التابات = عدد الأزرار اللي اسمها modeTab
        if (index >= 0 && index < tabs->findChildren<QPushButton*>(QStringLiteral("modeTab")).size()) {
            tabs->setCurrent(index, true);
            restoredAny = true;
        }
    }
    for (const StatefulControl& control : controls) {
        if (control.kind != StatefulKind::Tab) continue;
        auto* tabs = qobject_cast<QTabWidget*>(control.widget);
        const QVariant stored = storedValue(control.key);
        if (!stored.isValid()) continue;
        const int index = stored.toInt();
        if (index >= 0 && index < tabs->count()) {
            tabs->setCurrentIndex(index);
            restoredAny = true;
        }
    }
    settings.endGroup();
    m_stateRestored = true;
    // لو رجعنا أي حاجة، احسب تاني من غير تسجيل run
    if (restoredAny) apply(false);
}

// ---------------------------- التحقق من الإدخال ----------------------------
// بترجع true لو كل الحقول مقروءة
bool ExperimentBase::readFields() {
    bool allGood = true;
    for (Binding& b : m_bindings) {
        bool ok = false;
        b.field->value(&ok);
        // ! معناها "مش": علّم الحقل غلط لو القراءة فشلت
        b.field->setError(!ok, LanguageManager::instance().text("Enter a number or expression."));
        allGood = allGood && ok;
    }
    if (!allGood) {                                                  // no calculation is attempted from unreadable input
        m_calc->setEnabled(false);
        // ندور على أول حقل غلط
        Binding* firstInvalid = nullptr;
        for (Binding& b : m_bindings) {
            bool ok = false;
            b.field->value(&ok);
            if (!ok) { firstInvalid = &b; break; }
        }
        const bool canRestore = firstInvalid && firstInvalid->hasValid;
        m_reset->setVisible(false);
        m_restore->setVisible(canRestore);
        if (canRestore) m_restore->setText(LanguageManager::instance().text("Restore last valid value"));
        const QString noticeTitle = LanguageManager::instance().text("Invalid input");
        const QString noticeBody = LanguageManager::instance().text(
            "Enter a number or expression, such as 1.5 or 0.5*mm. The last valid diagram and result remain visible until corrected.");
        // break هنا معناها: أول NoticeCard بس
        for (NoticeCard* notice : findChildren<NoticeCard*>()) {
            notice->setNotice(noticeTitle, noticeBody, true);
            notice->show();
            break;
        }
        if (m_hint) m_hint->setText(LanguageManager::instance().text(m_haveLast
            ? "Correct the highlighted input; the last valid result is retained."
            : "Correct the highlighted input, then calculate again."));
        // شريط الحالة: {الحالة، النص الأوسط، التفاصيل، هل في خطأ}
        StatusInfo info{"Paused", LanguageManager::instance().text("Invalid input"),
                        LanguageManager::instance().text("Correct the highlighted field"), true};
        setStatusInfo(info, true);
        refreshMetas(true);
        emit m_ctx->message(LanguageManager::instance().text("Enter a number or expression, such as 1.5 or 0.5*mm."));
    }
    return allGood;
}

// بتحفظ في الذاكرة آخر قيمة صحيحة لكل حقل (لزر Restore)
void ExperimentBase::captureValid() {
    for (Binding& b : m_bindings) { bool ok = false; const double v = b.field->value(&ok); if (ok) { b.lastValid = v; b.hasValid = true; } }
}

// بتدور من الأحدث للأقدم (rbegin = من الآخر) على آخر run للتجربة دي، وترجع "RUN n"
QString ExperimentBase::lastRunLabel() const {
    for (auto it = m_ctx->log.runs().rbegin(); it != m_ctx->log.runs().rend(); ++it)
        if (it->experiment == m_experiment.toStdString()) return q(SessionLog::runLabel(it->id)).replace("#", "RUN ");
    // {} = نص فاضي
    return {};
}

// بيانات التقرير: آخر نتيجة (لو موجودة) ورقم الـ run
ReportContext ExperimentBase::reportContext() const {
    return {m_haveLast ? &m_last : nullptr, lastRunLabel().toStdString()};
}

// ---------------------------- لوحة النتائج ----------------------------
void ExperimentBase::addResultsPanel(QVBoxLayout* column, Panel* results) {
    if (!column || !results) return;

    // Every experiment uses the same full-height result surface. Share any spare vertical room
    // between visible sections so the final result does not stop above an empty strip at the bottom.
    results->setProperty("experimentResultsPanel", true);
    results->setTitle(QStringLiteral("Results"));
    // unpolish ثم polish: أعد تطبيق الستايل بعد تغيير الـ property
    if (results->style()) {
        results->style()->unpolish(results);
        results->style()->polish(results);
    }
    results->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    QVBoxLayout* resultsBody = results->body();
    resultsBody->setContentsMargins(
        ThemeManager::space(UiSpace::Section), ThemeManager::space(UiSpace::Standard),
        ThemeManager::space(UiSpace::Section), ThemeManager::space(UiSpace::Section));
    resultsBody->setSpacing(ThemeManager::space(UiSpace::Standard));

    // Larger display scales can make the answer, captions and explanation taller than the compact
    // Results tab. Keep the panel heading fixed and scroll its content rather than compressing
    // RegisterViews below their wrapped-text minimum, which caused labels and values to collide.
    // (بالعربي: بنشيل محتوى اللوحة ونحطه جوه QScrollArea، والعنوان يفضل ثابت)
    QWidget* bodyWidget = resultsBody->parentWidget();
    auto* panelLayout = qobject_cast<QVBoxLayout*>(results->layout());
    if (bodyWidget && panelLayout) {
        const int bodyIndex = panelLayout->indexOf(bodyWidget);
        if (bodyIndex >= 0) {
            panelLayout->removeWidget(bodyWidget);
            bodyWidget->setMinimumWidth(0);
            bodyWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
            // new: اعمل object جديد. results هو الأب، فيتمسح معاه تلقائيًا
            auto* scroll = new QScrollArea(results);
            scroll->setObjectName(QStringLiteral("experimentResultsScroll"));
            scroll->setProperty("experimentResultsScroll", true);
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setWidgetResizable(true);
            scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
            scroll->setFocusPolicy(Qt::StrongFocus);
            scroll->setWidget(bodyWidget);
            panelLayout->insertWidget(bodyIndex, scroll, 1);
        }
    }

    new ResultPanelContentSpacing(results);
    column->addWidget(results, 1);
}

// d = لوحة الرسمة، c = لوحة الـ chart، r = النتائج، dm و cm = النص الصغير فوق اللوحة
void ExperimentBase::setPanels(Panel* d, Panel* c, Panel* r, const QString& dm, const QString& cm) {
    m_diagramPanel = d; m_chartPanel = c; m_resultsPanel = r; m_diagramMeta = dm; m_chartMeta = cm;
    // الرسم البياني مكانُه دلوقتي Graphing Tools (زر "Send to graph")، فبنخبي لوحة
    // الـ chart اللي تحت الرسمة عشان الرسمة الرئيسية تاخد مساحتها. الاستثناء الوحيد:
    // صفحة خبّت الـ LineChart بتاعها وحطت محتوى مخصص مكانه (مجال أهداب مايكلسون) —
    // اللوحة ساعتها هي بيت المحتوى المخصص وبتفضل ظاهرة.
    if (c) {
        LineChart* chart = c->findChild<LineChart*>();
        if (!chart || !chart->isHidden()) c->setVisible(false);
    }
}

// بتحدّث النصوص الصغيرة فوق اللوحات. paused = النتيجة المعروضة قديمة
void ExperimentBase::refreshMetas(bool paused) {
    const QString run = lastRunLabel();
    // section(' ', 1): الجزء اللي بعد أول مسافة، يعني الرقم من "RUN 3"
    const QString number = run.section(' ', 1);
    // 0x2066 و 0x2069 رموز مخفية بتعزل اتجاه النص، عشان الرقم مايتلخبطش في العربي
    const QString isolatedNumber = number.isEmpty() ? QString() : QString(QChar(0x2066)) + number + QChar(0x2069);
    const QString isolatedRun = run.isEmpty() ? QString() : QString(QChar(0x2066)) + run + QChar(0x2069);
    if (m_diagramPanel) m_diagramPanel->setMeta(paused
        ? QString("LAST VALID") + (isolatedNumber.isEmpty() ? QString() : QString(" ") + isolatedNumber)
        : m_diagramMeta);
    if (m_chartPanel) m_chartPanel->setMeta(paused
        ? QString("STALE") + (isolatedRun.isEmpty() ? QString() : QString(" · ") + isolatedRun)
        : m_chartMeta);
    if (m_resultsPanel) {
        if (!paused) m_resultsPanel->setMeta(m_ctx->nextRunLabel());
        else if (m_haveLast) m_resultsPanel->setMeta("STALE",
            "Last valid result retained while the highlighted input is corrected.");
        else m_resultsPanel->setMeta("INPUT ERROR",
            "Correct the highlighted input before the first calculation.");
    }
}

// التلميح العادي. مابنكتبوش لو زر Restore ظاهر (يعني في خطأ)
void ExperimentBase::setNormalHint(const QString& text) {
    m_hintText = text;
    if (!m_restore->isVisible()) m_hint->setText(LanguageManager::instance().text(text));
}

// بترجع عنصر الرسم اللي جوه لوحة الرسمة
QWidget* ExperimentBase::diagramCanvas() const {
    if (!m_diagramPanel) return nullptr;
    QVBoxLayout* body = m_diagramPanel->body();
    for (int i = 0; i < body->count(); ++i) {
        if (QWidget* w = body->itemAt(i)->widget()) {
            if (auto* box = qobject_cast<AspectRatioBox*>(w)) return box->contentWidget();
            return w;      // the canvas inside the panel
        }
    }
    return nullptr;
}

// نفس الفكرة للـ chart
QWidget* ExperimentBase::chartWidget() const {
    if (!m_chartPanel) return nullptr;
    QVBoxLayout* body = m_chartPanel->body();
    for (int i = 0; i < body->count(); ++i) {
        if (QWidget* w = body->itemAt(i)->widget()) {
            if (auto* box = qobject_cast<AspectRatioBox*>(w)) return box->contentWidget();
            return w;      // the LineChart inside the panel
        }
    }
    return nullptr;
}

// ---------------------------- الأزرار ----------------------------
// footer لو موجود الأزرار تتحط فيه، وإلا تحت الحقول
void ExperimentBase::buildButtons(QVBoxLayout* fields, const QString& hint, QVBoxLayout* footer) {
    // Rebuilt in code (the old ExperimentActions.ui pair of fixed rows squeezed its buttons
    // until the labels clipped, worst in Arabic): a primary row, a wrapping secondary row,
    // the restore row that appears after an invalid input, and the hint. Object names,
    // controlIds and accessible names are unchanged — saved state, the tab chain and the
    // tests key on them, and the string literals stay the catalog keys they already were.
    auto* actionsWidget = new QWidget;
    auto* actionsLayout = new QVBoxLayout(actionsWidget);
    actionsLayout->setContentsMargins(0, 0, 0, 0);
    actionsLayout->setSpacing(ThemeManager::space(UiSpace::Tight));

    const int buttonHeight = ThemeManager::scaled(34);
    const auto configureButton = [buttonHeight](QPushButton* button, const QString& objectName) {
        button->setObjectName(objectName);
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumHeight(buttonHeight);
        return button;
    };

    // Primary row: Calculate always; Stop only on pages that actually move.
    auto* primaryRow = new QHBoxLayout;
    primaryRow->setContentsMargins(0, 0, 0, 0);
    primaryRow->setSpacing(ThemeManager::space(UiSpace::Compact));

    m_calc = configureButton(new QPushButton(QStringLiteral("Calculate")), QStringLiteral("primary"));
    m_calc->setAccessibleName("Calculate and simulate experiment");
    m_calc->setProperty("primaryAction", true);
    m_calc->setProperty("controlId", QStringLiteral("calculate"));
    m_calc->setToolTip("Calculate the current inputs and simulate the experiment.");
    m_calc->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    primaryRow->addWidget(m_calc);

    m_stop = configureButton(new QPushButton(QStringLiteral("Stop")), QStringLiteral("secondary"));
    m_stop->setAccessibleName("Stop experiment motion");
    m_stop->setProperty("controlId", QStringLiteral("stopSimulation"));
    m_stop->setToolTip("Stop the moving parts of the experiment. Calculate starts them again.");
    m_stop->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_stop->setVisible(hasExperimentMotion());
    m_stop->setEnabled(false);
    primaryRow->addWidget(m_stop);
    actionsLayout->addLayout(primaryRow);

    // Secondary row: Reset, Send to Notes and Graph wrap onto a second line when the column
    // is too narrow for all three labels, instead of shrinking until the text clips.
    auto* secondaryWidget = new QWidget(actionsWidget);
    secondaryWidget->setObjectName(QStringLiteral("secondaryActions"));
    secondaryWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* secondaryRow = new WrappingRowLayout(ThemeManager::space(UiSpace::Compact), secondaryWidget);

    const auto makeSecondary = [&secondaryRow, &configureButton](const QString& text, const QString& objectName) {
        auto* button = configureButton(new QPushButton(text), objectName);
        button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        secondaryRow->addWidget(button);
        return button;
    };
    m_reset = makeSecondary(QStringLiteral("Reset"), QStringLiteral("secondary"));
    m_reset->setProperty("controlId", QStringLiteral("resetParameters"));
    auto* send = makeSecondary(QStringLiteral("Send to Notes"), QStringLiteral("sendToNotes"));
    send->setAccessibleName("Send to Notes");
    send->setToolTip("Append the latest valid result to session Notes.");
    auto* sendGraph = makeSecondary(QStringLiteral("Graph"), QStringLiteral("sendToGraph"));
    sendGraph->setAccessibleName("Graph");
    sendGraph->setToolTip("Show this experiment's graph in Graphing Tools.");
    actionsLayout->addWidget(secondaryWidget);

    // Restore: full width, visible only while an invalid field offers its last valid value.
    m_restore = configureButton(new QPushButton(QStringLiteral("Restore input")), QStringLiteral("secondary"));
    m_restore->setProperty("controlId", QStringLiteral("restoreInput"));
    m_restore->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_restore->hide();
    actionsLayout->addWidget(m_restore);

    m_hint = new QLabel(hint, actionsWidget);
    m_hint->setObjectName(QStringLiteral("hint"));
    m_hint->setWordWrap(true);
    m_hintText = hint;
    actionsLayout->addWidget(m_hint);

    // No button ever shows less than its whole label: every action button's minimum width is
    // its current text width, refreshed whenever the language or theme changes the labels or
    // the font. The primary row then keeps its text at impossible widths instead of clipping,
    // and the secondary row wraps (see WrappingRowLayout) before that can happen.
    const QList<QPushButton*> actionButtons{m_calc, m_stop, m_reset, send, sendGraph, m_restore};
    const auto refreshMinimumWidths = [actionButtons] {
        for (QPushButton* button : actionButtons)
            button->setMinimumWidth(button->sizeHint().width());
    };
    refreshMinimumWidths();
    QTimer::singleShot(0, this, refreshMinimumWidths);   // re-measure once styles and fonts are polished
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, refreshMinimumWidths);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshMinimumWidths);

    QVBoxLayout* hostLayout = footer ? footer : fields;
    if (!footer) {
        fields->addSpacing(ThemeManager::space(UiSpace::Micro));
        actionsLayout->setSpacing(fields->spacing());
    }
    hostLayout->addWidget(actionsWidget);
    if (!footer) fields->addStretch();
    // ---- ربط كل زر بالكود بتاعه ----
    connect(send, &QPushButton::clicked, this, [this] { sendToNotes(); });
    connect(sendGraph, &QPushButton::clicked, this, [this] { sendToGraph(); });
    // Calculate: احسب وسجل run، ولو الحساب نجح شغّل الحركة
    connect(m_calc, &QPushButton::clicked, this, [this] {
        apply(true);
        if (hasExperimentMotion() && m_calc->isEnabled()) {
            const bool motionWasRunning = simulationRunning();
            startSimulation();
            // Publish a launch only on the stopped-to-running edge, through the shared Qt signal
            // boundary; audio and the page remain independent of one another.
            if (m_ctx && !motionWasRunning && simulationRunning()) emit m_ctx->bodySpawned();
        }
    });
    connect(m_stop, &QPushButton::clicked, this, [this] {
        stopSimulation();
    });
    // Reset: وقف الحركة، رجّع القيم الافتراضية، واحفظها
    connect(m_reset, &QPushButton::clicked, this, [this] {
        stopSimulation();
        reset();                                 // defaults for this module
        if (m_ctx) emit m_ctx->simulationReset(); // audio and other observers react via Qt signals
        if (!saveState(preferences())) {         // remember the reset state
            emit m_ctx->message(LanguageManager::instance().text(
                "The reset values could not be saved; they will be back to the previous ones next time."));
        }
    });
    // Restore: رجّع الحقول الغلط لآخر قيمة صحيحة
    connect(m_restore, &QPushButton::clicked, this, [this] {
        for (Binding& b : m_bindings)
            if (b.field->hasError() && b.hasValid) b.field->setValue(b.lastValid, b.field->decimals());
        apply(false);
    });
}

void ExperimentBase::resetToDefaults() {
    stopSimulation();
    reset();
}

// ---------------------------- الحركة (Simulation) ----------------------------
void ExperimentBase::startSimulation() {
    if (!hasExperimentMotion() || !ThemeManager::animationsEnabled()) return;
    startExperimentMotion();
    if (m_stop) m_stop->setEnabled(true);
}

void ExperimentBase::stopSimulation() {
    if (hasExperimentMotion()) stopExperimentMotion();
    if (m_stop) m_stop->setEnabled(false);
}

bool ExperimentBase::simulationRunning() const {
    // Motion-capable pages own different animation types (QVariantAnimation, timers, or
    // canvases with their own phase). The shared Stop button is their common active-state flag.
    return hasExperimentMotion() && m_stop && m_stop->isEnabled();
}

// بيتنادى لما الصفحة تستخبى
void ExperimentBase::hideEvent(QHideEvent* event) {
    stopSimulation();   // a hidden page's diagram must not keep repainting unseen
    QWidget::hideEvent(event);
}

// ---------------------------- عرض المشاكل بعد الحساب ----------------------------
// Report = نتيجة الحساب: هل متوقف، قايمة المشاكل، ونص الحالة
void ExperimentBase::applyIssues(const Report& r) {
    auto& language = LanguageManager::instance();
    // lambda للترجمة: النص الفاضي يفضل فاضي
    const auto translate = [&language](const std::string& source) {
        return source.empty() ? QString() : language.text(QString::fromStdString(source));
    };
    // امسح علامات الخطأ القديمة
    for (Binding& b : m_bindings) b.field->setError(false);
    const bool paused = r.paused;
    if (paused) stopSimulation();
    Binding* firstWithValue = nullptr;
    QString restoreSource;
    // علّم كل حقل فيه مشكلة، وافتكر أول واحد ليه قيمة سابقة
    for (const FieldIssue& issue : r.issues)
        if (Binding* b = find(q(issue.field))) {
            b->field->setError(true, translate(issue.message));
            if (!firstWithValue && b->hasValid) { firstWithValue = b; restoreSource = translate(issue.label); }
        }
    m_calc->setEnabled(!paused);
    m_reset->setVisible(!paused);
    m_restore->setVisible(paused && firstWithValue);
    // نكتب على زر Restore القيمة اللي هيرجعها
    if (paused && firstWithValue) {
        QString unit = firstWithValue->field->unit();
        if (unit == "integer" || unit == "order" || unit == "slits") unit.clear();            // labels, not units
        const double v = firstWithValue->lastValid;
        // number(v, 'f', n): الرقم بـ n خانات عشرية. وبنضيف + لو الحقل بيعرضها
        const QString value = QString(QChar(0x2066)) +
            (firstWithValue->field->showsPlus() && v > 0 ? QString("+") : QString()) +
            QString::number(v, 'f', firstWithValue->field->decimals()) +
            (unit.isEmpty() ? QString() : QString(" ") + unit) + QChar(0x2069);
        m_restore->setText(restoreSource + QString(" ") + value);
    }
    m_hint->setText(language.text(paused
        ? (firstWithValue ? "Restore the last-valid value, then calculate again." : "Edit the highlighted field to continue.")
        : m_hintText));

    StatusInfo info;
    if (paused) {
        const QString text = q(r.statusText);
        // النص بيتقسم عند " · " : أول جزء وباقي الكلام
        QString tail = text.section(" · ", 1);
        // أول حرف capital
        if (!tail.isEmpty()) tail[0] = tail[0].toUpper();
        info = {language.text("Paused"),
                language.text(text.section(" · ", 0, 0)),
                language.text(tail), true};
    } else if (!r.statusText.empty()) {
        // "Real image · positive distances" and "Converging element · UNDER-CORRECTED" are authored
        // sentences with a key of their own, so the whole line is looked up first. Only a line
        // without one is split, and then each half is looked up by itself.
        const QString text = q(r.statusText);
        const QString whole = language.text(text);
        if (whole != text) {
            info.mid = whole;
        } else {
            const QString head = text.section(" · ", 0, 0);
            const QString tail = text.section(" · ", 1);
            info.mid = tail.isEmpty() ? whole : language.text(head) + QStringLiteral(" · ") + language.text(tail);
        }
    }
    setStatusInfo(info, paused);
    refreshMetas(paused);
}

// ---------------------------- إرسال للملاحظات ----------------------------
// بتبني نص Markdown: ### عنوان ، - نقطة ، **خط تقيل** ، \n سطر جديد
void ExperimentBase::sendToNotes() {
    auto& language = LanguageManager::instance();
    if (!m_haveLast) { emit m_ctx->message(language.text("Nothing to send yet: calculate first")); return; }
    // The note is written in the language of the moment: the student reads it, and text that was
    // translated at display time only would otherwise go into the notes in English.
    const auto translated = [&language](const std::string& source) { return language.text(q(source)); };
    QString md = QString("### ") + language.text(m_experiment) + "\n\n" + translated(m_last.headline) + "\n";
    // [name, value] بيفك كل زوج لمتغيرين (structured binding). += ضيف على آخر النص
    for (const auto& [name, value] : m_last.parameters)
        md += QString("- ") + translated(name) + " = " + q(value) + "\n";
    for (const LcdRegister& r : m_last.registers) {
        md += QString("- **") + translated(r.title) + "**: ";
        QStringList parts;
        for (const auto& l : r.lines) parts << translated(l).trimmed();
        // join: لزّق العناصر وبينهم "; "
        md += parts.join("; ");
        if (!r.resultValue.empty()) md += QString(" ") + translated(r.resultLabel) + QString(" ") + q(r.resultValue);
        for (const auto& line : r.extraLines) md += QString("; ") + translated(line).trimmed();
        md += "\n";
    }
    m_ctx->appendNotes(md);
}

// ---------------------------- إرسال للرسم البياني ----------------------------
// بننشر رسم الصفحة الحالي (لو فيه LineChart) جوه snapshot التجربة، فـ Graphing Tools
// يقدر يرسمه كـ Chart layer بنفس المحاور والمنحنيات. الصفحات من غير chart panel
// (زي العدسات) بتنشر جدولها المعتاد بس، وGraphing Tools بيرسمه كـ Dataset layer.
void ExperimentBase::sendToGraph() {
    if (auto* chart = qobject_cast<LineChart*>(chartWidget())) {
        ChartData data;
        data.xLabel = chart->xAxisLabel().toStdString();
        data.yLabel = chart->yAxisLabel().toStdString();
        data.xMin = chart->xAxisMinimum();
        data.xMax = chart->xAxisMaximum();
        data.yMin = chart->yAxisMinimum();
        data.yMax = chart->yAxisMaximum();
        bool haveCurve = false;
        for (const ChartSeries& series : chart->series()) {
            if (series.points.isEmpty()) continue;
            std::vector<std::pair<double, double>>* target = nullptr;
            if (series.line) {
                target = haveCurve ? &data.curve2 : &data.curve;
                haveCurve = true;
            } else {
                target = &data.marker;
            }
            for (const QPointF& point : series.points)
                target->emplace_back(point.x(), point.y());
        }
        for (const ChartPoint& point : chart->annotationPoints())
            data.marker.emplace_back(point.x, point.y);
        const QStringList legends = chart->legendItems();
        if (!legends.isEmpty()) data.legend = legends.at(0).toStdString();
        if (legends.size() > 1) data.legend2 = legends.at(1).toStdString();
        if (!data.curve.empty() || !data.curve2.empty() || !data.marker.empty()) {
            Snapshot snapshot;
            if (const Snapshot* current = m_ctx->log.snapshot(m_experiment.toStdString()))
                snapshot = *current;
            else
                snapshot.experiment = m_experiment.toStdString();
            snapshot.chart = std::move(data);
            m_ctx->publish(snapshot);
        }
    }
    emit m_ctx->graphRequested(m_experiment);
}

// بتعرض أول نتيجتين في a و b ، ولو مفيش تانية تخفي b
void ExperimentBase::showRegisters(RegisterView* a, RegisterView* b, const Report& r) {
    // [0] أول عنصر ، [1] التاني (العد من صفر)
    if (!r.registers.empty()) a->setRegister(r.registers[0]);
    if (r.registers.size() > 1) { b->setRegister(r.registers[1]); b->show(); } else b->hide();
}

} // namespace phy104

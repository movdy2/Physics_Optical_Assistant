// #pragma once: أمر للـ compiler إن الملف ده يتقرا مرة واحدة بس في كل ترجمة
// (حماية من التضمين المتكرر لو أكتر من ملف عمل #include له)
#pragma once

// ----- #include: هات تعريفات من ملفات تانية -----
// "" = ملف من المشروع. <> = ملف من مكتبة
#include "BasePage.h"          // الأب المباشر لـ ExperimentBase
#include "ExperimentReports.h" // Report و ReportContext (نتيجة الحساب)
#include "data/Preferences.h"  // IPreferences: واجهة حفظ/قراءة الإعدادات

#include <QStringList>         // QStringList = قايمة نصوص
#include <vector>              // std::vector = مصفوفة ديناميكية (C++ قياسية)

// ----- تصريح مسبق (forward declaration) -----
// بنقول للـ compiler "فيه كلاسات بالأسماء دي موجودة بعدين" من غير ما نجيب تعريفها الكامل.
// ليه؟ عشان نقدر نشاور عليها بمؤشر T* من غير #include.
// القاعدة: لو محتاج تعرف حجم/محتوى الكلاس استخدم #include، لو بس مؤشر/مرجع اكفي بالتصرير المسبق.
class QHideEvent;   // كلاس Qt لحدث الإخفاء
class QLabel;       // كلاس Qt لعرض نص
class QPushButton;  // كلاس Qt لزر ضغط
class QVBoxLayout;  // كلاس Qt لترتيب رأسي

// namespace: "عيلة" للأسماء عشان ماتتخانقش مع أسماء في مكتبات تانية
namespace phy104 {

// تصريح مسبق لكلاسات المشروع اللي هنشاور عليها بمؤشرات بس
class AppContext;    // سياق التطبيق (السجل، الإعدادات، الإشارات المشتركة)
class Panel;         // لوحة (رسمة/رسم بياني/نتائج)
class RegisterView;  // عرض بطاقة نتيجة
class UnitField;     // حقل إدخال بوحدة قياس

/// ============================================================================
/// ExperimentBase: الكلاس "الأب" المشترك لكل صفحات التجارب.
///
/// ExperimentBase هو QWidget (عن طريق BasePage) وبيملك كل حاجة متطابقة بين شاشات التجارب:
///   * عنوان الصفحة / الهيدر "احسب وحاكي" / "احفظ وصدّر" (في BasePage)
///   * أزرار: Calculate، Stop، Send to Notes، Reset، Restore
///   * حقول إدخال مربوطة (bound) بنمط "متوقف / آخر قيمة صحيحة"
///   * لوحة النتائج اليمين + بطاقتي نتيجة منسقتين
///   * منطق مشترك: إرسال للملاحظات، تحديث بطاقات النتائج، apply-issues
///   * حفظ/استرجاع قيم الحقول لكل تجربة عبر الـ preferences (saveState / restoreState)
///
/// الكلاسات الملموسة (Refraction, Lenses, Prisms, Wave, Newton's Rings, Michelson,
/// Thin-Film, Grating, Single-Slit, Polarization, Thick Lens) بترث منه — مباشرة أو عن طريق
/// ExperimentPage / ModelPage — وبتنفذ apply() / reset().
/// ============================================================================
class ExperimentBase : public BasePage {
    // Q_OBJECT: ماكرو Qt لازم لأي كلاس فيه signals/slots أو QObject features.
    // (بيولّد كود meta-object). لازم يكون أول حاجة جوه الكلاس.
    Q_OBJECT

public:
    // ----- Constructor -----
    // نفس اسم الكلاس. بياخد: العنوان، العنوان الفرعي، اسم التجربة، السياق، والأب (اختياري = nullptr).
    // parent = nullptr معناها العنصر مش جوه عنصر أب (لحد ما يتضاف لاحقًا).
    ExperimentBase(const QString& title, const QString& subtitle, const QString& experiment,
                   AppContext* context, QWidget* parent = nullptr);

    // ----- حفظ الحالة -----
    /// احفظ قيمة كل حقل إدخال مربوط تحت `ui/experimentState/<experiment>/<fieldId>`
    /// في معاملة (transaction) واحدة.
    /// بترجع هل المعاملة نجحت (commit): false معناها القيم اللي على الشاشة ماتكتبتش على القرص،
    /// ودي اللحظة الوحيدة اللي لسه يقدر المستخدم يتقال فيها كده.
    ///
    /// [[nodiscard]]: لو الدالة بترجع قيمة، الـ compiler يحذّر لو المستدعي رماهاش.
    /// const بعد القوس: الدالة مابتغيرش حاجة في الـ object.
    /// IPreferences& = reference (اسم تاني لنفس الـ object، مش نسخة).
    [[nodiscard]] bool saveState(IPreferences& settings) const;

    /// استرجع كل حقل مربوط من الـ preferences.
    /// بتأثر بس أول مرة تتادى للصفحة دي (التعديلات في الجلسة ماتتمسحش بـ restore بعدها).
    void restoreState(IPreferences& settings);

    /// true لما restoreState() تكون اتطبت للـ instance دي.
    /// { return x; } = جسم دالة inline جوه الكلاس.
    bool stateRestored() const { return m_stateRestored; }

    /// مفاتيح الـ preferences اللي saveState() بتكتبها للصفحة دي، نسبةً لـ
    /// `ui/experimentState/<experiment>`: `stateVersion`، وid كل حقل مربوط، و
    /// `control/<type>/<key>` لكل عنصر تحكم له مفتاح. الاختبارات بتقارن القايمة دي مع
    /// tests/experiment_state_keys.txt ومع المفاتيح اللي الصفحات بتكتبها فعلًا،
    /// فمفتاح مايتضافش/يتغير اسمه/يتحذف من غير ما ناخد بالنا.
    QStringList stateKeys() const;

    /// إصدار ترتيب الحالة لكل صفحة اللي saveState() بتكتبه. زوّده كل ما معنى مفتاح يتغير:
    /// عناصر التحكم بتترجع بس من حالة مكتوبة بالإصدار الحالي.
    /// static constexpr: قيمة ثابتة وقت الترجمة، مش محتاجة object.
    static constexpr int kStateVersion = 2;

    /// اسم التجربة اللي الجلسة بتستخدمه ("Thin-Film Interference"، ...).
    QString experimentName() const { return m_experiment; }

    /// كانفس الرسمة والـ chart الحيين، بيتاخدوا في التقرير القابل للطباعة.
    QWidget* diagramCanvas() const;
    QWidget* chartWidget() const;

    /// ابدأ أو وقف أنيميشن الرسمة اللي بتملكها الصفحة. Calculate و Stop بيشاركوا دورة الحياة دي
    /// مع إخفاء الصفحة، والـ reset، ومعالجة الإدخال الغلط.
    void startSimulation();
    void stopSimulation();
    bool simulationRunning() const;

    /// Stop any running motion and put this experiment back to its built-in defaults
    /// (the protected reset()), without saving — the caller batches the save state.
    /// Used by the dashboard's "New session" to reset every experiment page at once.
    void resetToDefaults();

protected:
    // ----- struct Binding: صف واحد في جدول الحقول المربوطة -----
    // struct = مجموعة بيانات مع بعض (members). كلهم public افتراضيًا.
    // {a, b, c} = aggregate initialization: التهيئة بترتيب الأعضاء.
    // - id: الاسم الثابت للحقل (مفتاح الحفظ)
    // - field: مؤشر لحقل الإدخال الفعلي
    // - lastValid: آخر قيمة صحيحة (لزر Restore)
    // - hasValid: هل في قيمة صحيحة محفوظة أصلًا؟
    struct Binding { QString id; UnitField* field; double lastValid = 0; bool hasValid = false; };

    // ----- setLegacyStateExperiment: اسم قديم للتجربة (للتوافق مع حالة محفوظة قديمة) -----
    // { m_x = x; } = جسم inline.
    void setLegacyStateExperiment(const QString& experiment) { m_legacyStateExperiment = experiment; }

    // ----- bind: اربط حقل إدخال باسمه -----
    // attachGenericSlider = true: ضيف slider عام للحقل (لو فيه spec في SliderRanges).
    // false = الصفحة عندها slider خاص بيها، فمتضيفش واحد مكرر.
    void bind(const QString& id, UnitField* field, bool attachGenericSlider = true);

    // ----- readFields: اقرا كل الحقول المربوطة -----
    // بتحلل كل حقل، وتعلّم الغلط على اللي مش مقروء. بترجع false لو فيه فشل.
    bool readFields();

    // ----- captureValid: احفظ القيم الحالية كـ "آخر قيمة صحيحة" -----
    void captureValid();

    // ----- applyIssues: اعرض المشاكل بعد الحساب -----
    // أخطاء inline على الحقول، الأزرار، شريط الحالة، لمبة المحرك.
    void applyIssues(const Report& report);

    // ----- showRegisters: اعرض أول نتيجتين في بطاقتين -----
    void showRegisters(RegisterView* first, RegisterView* second, const Report& report);

    // ----- reportContext: بيانات التقرير (آخر نتيجة + رقم الـ run) -----
    ReportContext reportContext() const;

    // ----- lastRunLabel: "RUN 021" لآخر run للتجربة دي، أو "" -----
    QString lastRunLabel() const;

    /// ضيف سطح النتائج المشترك ووزّع المساحة الرأسية الفاضية بين أقسام النتائج الظاهرة.
    void addResultsPanel(QVBoxLayout* column, Panel* results);

    // ----- setPanels: حدّد لوحات الرسمة/الـ chart/النتائج والنصوص الصغيرة فوقهم -----
    void setPanels(Panel* diagram, Panel* chart, Panel* results,
                   const QString& diagramMeta, const QString& chartMeta);

    // ----- refreshMetas: حدّث النصوص الصغيرة فوق اللوحات -----
    // paused = النتيجة المعروضة قديمة (متوقفة).
    void refreshMetas(bool paused);

    // ----- buildButtons: ابنِ الأزرار -----
    // footer = nullptr: الأزرار تتحط تحت الحقول. لو اتبعت footer، تتحط فيه (sticky actions).
    void buildButtons(QVBoxLayout* fields, const QString& hint, QVBoxLayout* footer = nullptr);

    // ----- sendToNotes: ضيف آخر نتيجة صحيحة لملاحظات الجلسة (Markdown) -----
    void sendToNotes();

    // ----- sendToGraph: انشر رسم الصفحة الحالي واعرضه في Graphing Tools -----
    void sendToGraph();

    // ----- setNormalHint: التلميح العادي (مابنكتبش لو زر Restore ظاهر) -----
    void setNormalHint(const QString& text);

    // ----- دوال افتراضية (virtual) للحركة -----
    // virtual: الكلاسات الوريثة تقدر تعيد تعريفها (override).
    // {} = جسم فاضي (التنفيذ الافتراضي: مفيش حركة).
    // الصفحات اللي فيها حركة بتعمل opt-in عشان Calculate تبدأ visuals و Stop توقفهم.
    virtual bool hasExperimentMotion() const { return false; }
    virtual void startExperimentMotion() {}
    virtual void stopExperimentMotion() {}

    // ----- المتغيرات (members) -----
    // m_ بادئة اختصار member.
    QString m_experiment;              // اسم التجربة
    QString m_legacyStateExperiment;   // اسم قديم (اختياري) للتوافق
    std::vector<Binding> m_bindings;   // كل الحقول المربوطة
    Report m_last;                     // آخر نتيجة حساب
    bool m_haveLast = false;           // هل في نتيجة سابقة؟
    bool m_stateRestored = false;      // هل restoreState() اتطبت مرة؟
    // مؤشرات لأربع أزرار (nullptr = لسه ماتعملوش)
    QPushButton *m_calc = nullptr, *m_stop = nullptr, *m_reset = nullptr, *m_restore = nullptr;
    QLabel* m_hint = nullptr;          // التلميح

    // ----- دوال افتراضية خالصة (pure virtual) -----
    // = 0 معناها: الكلاس ده مش بينفذها، وكل وريث لازم ينفذها بنفسه.
    // عشان كده ExperimentBase كلاس abstract (ميتعملوش object مباشر).
    // apply(record): احسب واعرض. record = هل تسجل run في السجل؟
    virtual void apply(bool record) = 0;
    // reset(): رجّع القيم الافتراضية للتجربة.
    virtual void reset() = 0;

    // ----- hideEvent: لما الصفحة تستخبى -----
    // override: بنعيد تعريف دالة من الأب (QWidget). بتوقف حركة الرسمة عشان مايفضلش يعيد الرسم وهو مخفي.
    void hideEvent(QHideEvent* event) override;

private:
    // ----- find: دوّر على Binding بالاسم، وترجع مؤشر ليه أو nullptr -----
    // private = للكلاس نفسه بس.
    Binding* find(const QString& id);

    // ----- لوحات الصفحة الثلاثة (رسمة، chart، نتائج) -----
    Panel *m_diagramPanel = nullptr, *m_chartPanel = nullptr, *m_resultsPanel = nullptr;

    // ----- نصوص صغيرة فوق اللوحات + نص التلميح -----
    QString m_diagramMeta, m_chartMeta, m_hintText;
};

} // namespace phy104

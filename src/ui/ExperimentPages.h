// ============================================================================
// ملف الترويسة (Header File) الخاص بصفحات التجارب الفيزيائية (ExperimentPages.h)
// يعرّف هذا الملف الواجهات والكلاسات الأساسية لأربع تجارب في علم البصريات:
//   1. RefractionPage : الانكسار وقانون سنل والانعكاس الكلي الداخلي (TIR)
//   2. LensesPage     : العدسات الرقيقة والمرايا الكروية
//   3. PrismsPage     : المنشور الثلاثي، زاوية النهاية الصغرى للانحراف، والتشتت
//   4. WavePage       : تداخل الموجات (تجربة الشق المزدوج ليونج)
// ============================================================================

#pragma once
#include "ExperimentBase.h"

// تصريحات مسبقة (Forward Declarations) لكلاسات Qt القياسية لتسريع وقت التجميع (Compilation)
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QStackedWidget;
class QTabWidget;
class QTableWidget;

namespace phy104 {

// تصريحات مسبقة لكلاسات التطبيق المخصصة ولوحات الرسم البياني والفيزيائي
class AppContext;       // سياق التطبيق العام (الإعدادات، السجل، الأوساط الجاهزة)
class RegisterView;     // عرض القيم والنتائج الرقمية في جداول منسقة
class LensCanvas;       // لوحة رسم تفاعلية للعدسات الرقيقة
class LineChart;        // عنصر الرسم البياني الخطي
class MirrorCanvas;     // لوحة رسم تفاعلية للمرايا الكروية
class ModeTabs;         // تبويبات التبديل بين أوضاع التجربة المختلفة
class NoticeCard;       // بطاقة عرض الملاحظات والتحذيرات الفيزيائية
class Panel;            // حاوية واجهة مستخدم بعناوين وإطارات موحدة
class PrismCanvas;      // لوحة رسم مسار الأشعة داخل المنشور
class RefractionCanvas; // لوحة رسم تفاعلية لقانون سنل والانكسار
class TirCanvas;        // لوحة رسم تفاعلية للانعكاس الكلي الداخلي
class ToggleBar;        // زر تبديل (تشغيل/إيقاف) لخيارات العرض
class UnitField;        // حقل إدخال رقمي مرفق بوحدة قياس
class WaveCanvas;       // لوحة محاكاة ثنائية الأبعاد لتداخل الشق المزدوج
enum class WaveParticleMode; // تعداد يحدد وضع الجسيمات (ضوء مترابط، فوتون مفرد، إلكترونات)

/// طبقة وسيطة بسيطة (Thin forwarding layer) للحفاظ على التوافق مع ReportPage (QList<ExperimentPage*>).
/// كل المنطق المشترك للتجارب موجود في الكلاس الأب ExperimentBase؛
/// وهذا الكلاس لا يضيف شيئاً سوى المُنشئ (Constructor)، ويبقى كلاساً مجرداً (Abstract) لأن دالتي apply() و reset() افتراضيتان نقيتان (Pure virtual).
class ExperimentPage : public ExperimentBase {
    Q_OBJECT
public:
    ExperimentPage(const QString& title, const QString& subtitle, const QString& experiment,
                   AppContext* context, QWidget* parent = nullptr)
        : ExperimentBase(title, subtitle, experiment, context, parent) {}
};

/// ============================================================================
/// التجربة 01: الانكسار والانعكاس الكلي الداخلي (Refraction & TIR)
/// تعالج قانون سنل (حالتان) وشاشة الانعكاس الكلي الداخلي (حالة واحدة)
/// ============================================================================
class RefractionPage : public ExperimentPage {
    Q_OBJECT
public:
    explicit RefractionPage(AppContext* context, QWidget* parent = nullptr);

protected:
    // تنفيذ الحسابات الفيزيائية وتحديث الرسوم؛ إذا كان record=true تُسجل التجربة في السجل
    void apply(bool record) override;
    // إعادة ضبط كافة الحقول والقيم إلى الوضع الافتراضي
    void reset() override;
    // تشير إلى أن هذه الصفحة تدعم حركة/محاكاة بصرية متحركة
    bool hasExperimentMotion() const override { return true; }
    // بدء وإيقاف حركة المحاكاة الضوئية على اللوحة
    void startExperimentMotion() override;
    void stopExperimentMotion() override;

private:
    // دوال مساعدة لإدارة التفاعل بين القوائم المنسدلة وحقول الإدخال الرقمية
    void onMediumChosen(QComboBox* combo, UnitField* field);
    void onIndexEdited(QComboBox* combo, UnitField* field);
    // تحديث حقل زاوية السقوط عند سحب الشعاع مباشرة بالماوس على لوحة الرسم
    void setIncidenceAngleFromDiagram(double angleDegrees);
    // إرجاع الاسم المقروء للوسط البصري المختار
    QString mediumName(QComboBox* combo) const;
    // تحديث النصوص والعناوين واللوحة المعروضة عند التبديل بين الانكسار و TIR
    void updateModeTexts();

    // --- عناصر واجهة المستخدم والتحكم ---
    ModeTabs* m_mode;                          // تبويب التبديل بين Refraction و TIR
    QComboBox *m_med1, *m_med2;                // قوائم اختيار وسط السقوط ووسط النفاذ
    UnitField *m_n1, *m_n2, *m_theta;          // معاملات الانكسار (n1, n2) وزاوية السقوط (θ1)
    UnitField *m_sigmaN1, *m_sigmaN2, *m_sigmaTheta; // حقول مقدار عدم اليقين القياسي (1σ)

    // --- عناصر العرض والرسم ---
    QStackedWidget* m_canvasStack;             // مكدس للتبديل بين لوحة الانكسار ولوحة TIR
    QTabWidget* m_visualizationTabs = nullptr; // تبويبات التبديل بين الرسم التخطيطي والتحليل البياني
    RefractionCanvas* m_canvas;                // لوحة رسم الانكسار العادي
    TirCanvas* m_tirCanvas;                    // لوحة رسم الانعكاس الكلي الداخلي
    LineChart* m_chart;                        // الرسم البياني (الانحدار الخطي أو مسح الزاوية الحرجة)
    Panel *m_diagram, *m_chartPanel, *m_results; // اللوحات الرئيسية (الرسم، المخطط، النتائج)
    RegisterView *m_reg1, *m_reg2;             // جداول عرض النتائج المحسوبة
    NoticeCard* m_notice;                      // بطاقة الملاحظات الفيزيائية (مثل حدوث انعكاس كلي)
    bool m_lastModeTir = false;                // لتتبع الوضع السابق وضبط الزاوية الافتراضية عند التبديل
};

/// ============================================================================
/// التجربة 02: العدسات الرقيقة والمرايا الكروية (Lenses & Mirrors)
/// تستخدم كل حالة كامل مساحة العمل الوسطى لعرض مسار الأشعة الرئيسية
/// ============================================================================
class LensesPage : public ExperimentPage {
    Q_OBJECT
public:
    explicit LensesPage(AppContext* context, QWidget* parent = nullptr);

protected:
    void apply(bool record) override;
    void reset() override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;

private:
    void updateModeTexts(); // تحديث النصوص واللوحة عند التبديل بين العدسة والمرآة
    void onTypeChosen();    // تحديث إشارة f و R عند تغيير نوع العدسة/المرآة (مجمعة/مفرقة)
    void onFocalEdited();   // تحديث النوع ونصف القطر R تلقائياً عند تعديل البعد البؤري f
    void onRadiusEdited();  // تحديث النوع والبعد البؤري f = R/2 عند تعديل نصف القطر R

    // --- عناصر واجهة المستخدم والتحكم ---
    ModeTabs* m_mode;                // تبويب التبديل بين العدسة الرقيقة (Thin lens) والمرآة (Mirror)
    QComboBox* m_type;               // قائمة نوع العنصر (مجمعة/مفرقة أو مقعرة/محدبة)
    QLabel* m_typeLabel;             // عنوان القائمة المنسدلة (Lens type / Mirror type)
    QWidget* m_radiusBlock;          // حاوية حقل نصف قطر التكور (تظهر في وضع المرآة فقط)
    UnitField *m_f, *m_r, *m_s, *m_h;// البعد البؤري (f)، نصف القطر (R)، بُعد الجسم (do)، طول الجسم (ho)
    UnitField *m_sigmaF, *m_sigmaS, *m_sigmaH; // حقول عدم اليقين القياسي (1σ)

    // --- عناصر العرض والرسم ---
    QStackedWidget* m_centerStack;         // مكدس للتبديل بين مساحة رسم العدسة ومساحة رسم المرآة
    QWidget* m_lensRayControls = nullptr;  // حاوية أزرار إظهار/إخفاء أشعة العدسة
    QWidget* m_mirrorRayControls = nullptr;// حاوية أزرار إظهار/إخفاء أشعة المرآة
    LensCanvas* m_lens;                    // لوحة رسم العدسة الرقيقة
    MirrorCanvas *m_mirrorSmall, *m_mirrorBig; // لوحات رسم المرآة (صغيرة مخفية + كبيرة تفصيلية)
    Panel *m_lensPanel, *m_mirrorSmallPanel, *m_mirrorBigPanel, *m_results;
    RegisterView *m_reg1, *m_reg2;         // جداول عرض خصائص الصورة المتكونة
    NoticeCard* m_notice;                  // بطاقة الملاحظات (حقيقية/تقديرية، معتدلة/مقلوبة)
    QLabel* m_caption;                     // تعليق نصي توضيحي أسفل النتائج
    bool m_syncing = false;                // راية لمنع الحلقات اللانهائية عند مزامنة الحقول (f و R)

    // --- أزرار تبديل الأشعة الرئيسية (Item 18) ---
    ToggleBar* m_rayParallel = nullptr; // الشعاع الموازي للمحور الأصلي
    ToggleBar* m_rayFocal = nullptr;    // الشعاع المار بالبؤرة
    ToggleBar* m_rayCenter = nullptr;   // الشعاع المار بالمركز البصري
};

/// ============================================================================
/// التجربة 03: المنشور الثلاثي، النهاية الصغرى للانحراف، والتشتت (Prisms)
/// ============================================================================
class PrismsPage : public ExperimentPage {
    Q_OBJECT
public:
    explicit PrismsPage(AppContext* context, QWidget* parent = nullptr);

protected:
    void apply(bool record) override;
    void reset() override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;

private:
    // حساب معامل الانكسار للوسط عند طول موجي معين (باستخدام معادلة كوشي إن توفرت)
    double indexOf(QComboBox* combo, double wavelengthNm) const;
    // ضبط زاوية السقوط تلقائياً على زاوية النهاية الصغرى للانحراف (i_min)
    void setMinimumDeviation();
    // تطبيق أحد السيناريوهات الجاهزة للمنشور
    void applyPreset(double apex, double incidence, const QString& material, const QString& surround);

    // --- عناصر واجهة المستخدم والتحكم ---
    ModeTabs* m_mode;                                // شعاع مفرد (Single ray) أو ضوء أبيض (White light)
    QComboBox *m_lightSource = nullptr, *m_material, *m_surround; // مصدر الضوء، مادة المنشور، الوسط المحيط
    QLabel *m_materialLabel, *m_surroundLabel;       // عناوين تعرض معامل الانكسار المحسوب حالياً
    UnitField *m_apex, *m_incidence, *m_lambda;      // زاوية الرأس (A)، زاوية السقوط (i1)، الطول الموجي (λ)
    UnitField *m_sigmaNPrism, *m_sigmaNMedium, *m_sigmaApex, *m_sigmaIncidence, *m_sigmaLambda; // عدم اليقين (1σ)

    // أزرار السيناريوهات الجاهزة وزر البحث عن أقل انحراف
    QPushButton *m_presetEquilateral, *m_presetMinDev, *m_presetThin, *m_presetHighIndex;
    QPushButton* m_btnMinDev;
    ToggleBar* m_chkNormals; // إظهار/إخفاء الأعمدة المقامة على أسطح المنشور
    ToggleBar* m_chkBends;   // إظهار/إخفاء زوايا الانحراف على الرسم
    bool m_syncing = false;  // راية لمنع التحديث المتداخل أثناء تطبيق السيناريوهات الجاهزة

    // --- عناصر العرض والرسم ---
    PrismCanvas* m_canvas;                    // لوحة رسم مسار الأشعة والتشتت الطيفي داخل المنشور
    LineChart* m_chart;                       // منحنى زاوية الانحراف (δ) مقابل زاوية السقوط (i1)
    Panel *m_diagram, *m_chartPanel, *m_results;
    RegisterView* m_reg;                      // جدول عرض الزوايا والانحراف
    NoticeCard *m_noticeInline, *m_noticeExit;// بطاقات ملاحظات لمسار الشعاع الداخلي وحالة الخروج
    QLabel* m_footnote;                       // حاشية توضيحية أسفل الملاحظات
};

/// ============================================================================
/// التجربة 04: تداخل الموجات - تجربة الشق المزدوج ليونج (Wave Interference)
/// تشمل محاكاة الموجات، الفوتونات المفردة، الإلكترونات، ووضع القياس بالميكروسكوب
/// ============================================================================
class WavePage : public ExperimentPage {
    Q_OBJECT
public:
    explicit WavePage(AppContext* context, QWidget* parent = nullptr);

protected:
    void apply(bool record) override;
    void reset() override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;

private:
    void onPresetChosen();          // تحديث الطول الموجي عند اختيار مصدر ضوء جاهز
    void onWavelengthEdited();      // تحويل القائمة إلى Custom عند تعديل λ يدوياً
    void onParticleModeChanged();   // الاستجابة لتغيير وضع الجسيمات
    // ضبط حالة الواجهة والطول الموجي (مع تثبيت طول موجة دي برولي في وضع الإلكترونات)
    void setParticleMode(WaveParticleMode mode, bool updateCombo = true);
    void updateMeasurementControls(); // تفعيل/تعطيل الحقول حسب وضع التوقع أو القياس العكسي
    void updateMicroscopeDisplay();   // تحديث قراءة الميكروسكوب والجدول والتوفيق الخطي لـ β
    void recordMicroscopeReading();   // تسجيل قراءة جديدة مقربة لأقرب 0.01 mm
    void clearMicroscopeReadings();   // مسح جميع قراءات الميكروسكوب المسجلة

    // --- عناصر التحكم الأساسية ---
    QComboBox *m_source, *m_labMode, *m_inferenceTarget, *m_particleMode;
    WaveParticleMode m_activeParticleMode; // الوضع الفعلي الحالي للجسيمات
    double m_lastLightWavelengthNm = 532.0;// حفظ آخر طول موجي ضوئي لاستعادته بعد الخروج من وضع الإلكترونات
    double m_lastLightSigmaLambdaNm = 0.0; // حفظ آخر عدم يقين للطول الموجي الضوئي
    UnitField *m_lambda, *m_d, *m_L, *m_order; // الطول الموجي (λ)، المسافة بين الشقين (d)، بُعد الشاشة (L)، الرتبة (m)
    UnitField *m_sigmaLambda, *m_sigmaD, *m_sigmaL; // عدم اليقين القياسي (1σ)
    UnitField *m_slitWidth, *m_intensityRatio, *m_measuredPosition, *m_sigmaMeasuredPosition; // عرض الشق، نسبة الشدة، والموضع المقاس

    // --- عناصر التحكم في وضع القياس والجسيمات ---
    QWidget* m_measurementFields = nullptr;   // حاوية حقول وضع القياس العكسي
    QWidget* m_particleRunControls = nullptr; // حاوية شريط معدل إطلاق الجسيمات وعداد الكشف
    QSlider* m_particleRate = nullptr;        // شريط تعديل معدل الإطلاق (1 إلى 50 جسيم/ثانية)
    QLabel *m_particleRateCaption = nullptr, *m_particleRateValue = nullptr, *m_detectionCountLabel = nullptr;
    QPushButton* m_clearDetectionsButton = nullptr; // زر مسح النقاط المتراكمة على الشاشة

    // --- عناصر الميكروسكوب المتحرك (Travelling Microscope) ---
    QLabel *m_microscopeReadout = nullptr, *m_microscopeFit = nullptr; // القراءة الحالية ونتيجة التوفيق الخطي
    QTableWidget* m_microscopeTable = nullptr; // جدول حفظ القراءات (الرقم، الرتبة، القراءة، الفرق)
    QPushButton *m_recordMicroscopeReading = nullptr, *m_clearMicroscopeReadings = nullptr;
    std::vector<SlitFringeReading> m_microscopeReadings; // قائمة القراءات المخزنة في الذاكرة
    bool m_preservingSavedMicroscopeReadings = false;    // راية لمنع مسح القراءات المستعادة أثناء التهيئة الأولية
    double m_modelFringeSpacingMm = 0.0;                 // قيمة تباعد الهدب النظرية (β = λL/d)

    // --- خيارات العرض والرسوم ---
    ToggleBar* m_chkExact;     // استخدام المسار الهندسي الدقيق بدلاً من تقريب الزوايا الصغيرة
    ToggleBar* m_chkEnvelope;  // إظهار غلاف الحيود الناتج عن عرض الشق المفرد (a)
    ModeTabs* m_view;          // التبديل بين عرض الشدة الضوئية (Intensity) وجبهات الموجات (Wavefronts)
    WaveCanvas* m_canvas;      // لوحة المحاكاة ثنائية الأبعاد
    LineChart* m_chart;        // منحنى توزيع شدة الإضاءة على الشاشة (I / Imax)
    QLabel* m_chartReadout = nullptr; // نص تفاعلي يعرض إحداثيات مؤشر الماوس على الرسم البياني
    QLabel* m_physicsGuide = nullptr; // شريط القوانين والمثال المحلول أسفل المحاكاة
    Panel *m_diagram, *m_chartPanel, *m_results;
    RegisterView *m_reg1, *m_reg2;
    NoticeCard* m_notice;
};

} // namespace phy104

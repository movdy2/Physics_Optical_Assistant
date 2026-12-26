// ============================================================================
// ملف الترويسة الخاص بصفحات التجارب القائمة على النماذج (ModelExperimentPages.h)
// يعرّف هذا الملف الكلاس الأساسي المجرد المشترك (ModelPage) وسبع صفحات تجارب
// في البصريات الموجية:
//   1. NewtonRingsPage  : حلقات نيوتن
//   2. MichelsonPage    : مقياس تداخل مايكلسون
//   3. ThinFilmPage     : تداخل الأغشية الرقيقة
//   4. GratingPage      : محزوز الحيود
//   5. SingleSlitPage   : حيود الشق المفرد
//   6. PolarizationPage : قانون مالوس للاستقطاب
//   7. BrewsterPage     : زاوية بروستر
// ============================================================================

#pragma once
#include "ExperimentPages.h"
#include "WaveExperiments.h"

class QCheckBox;
class QLabel;
class QSlider;
class QTimer;
class QVBoxLayout;
class QWidget;

namespace phy104 {

class ToggleBar;

/// ============================================================================
/// الكلاس الأساسي المشترك لشاشات التجارب القائمة على النماذج (ModelPage)
/// يوفر التخطيط الموحد: عناصر التحكم على اليسار، الرسم التخطيطي والمخطط البياني في الوسط،
/// ولوحة النتائج المشتركة على اليمين.
/// يقوم كل كلاس فرعي ببناء حقوله في المُنشئ وتنفيذ الدوال الافتراضية:
/// compute() و updateCanvas() و resetFields().
/// ============================================================================
class ModelPage : public ExperimentPage {
    Q_OBJECT
protected:
    ModelPage(const QString& title, const QString& subtitle, const QString& experiment, AppContext* context, QWidget* parent);

    // إنشاء حقل إدخال رقمي (UnitField) مع عنوانه وإضافته مباشرة إلى تخطيط الحقول
    UnitField* addField(const QString& id, const QString& label, const QString& unit, double value, int decimals, bool signedValue = false, bool spinner = false, double step = 1);
    /// إنشاء حقل وربطه بالمعرّف دون وضعه في التخطيط (مفيد للحقول التي توضع داخل القوائم المطوية Foldouts).
    UnitField* makeField(const QString& id, const QString& unit, double value, int decimals, bool signedValue = false);
    /// إنشاء قائمة منسدلة يحمل كل عنصر فيها قيمة رقمية (itemData).
    QComboBox* addCombo(const QString& label, const QStringList& items, const QList<double>& values);
    // إنشاء شريط تبويبات الأوضاع (ModeTabs) في أعلى لوحة التحكم
    ModeTabs* addTabs(const QStringList& tabs);
    /// بناء التخطيط ثلاثي الأعمدة (يُستدعى مرة واحدة بعد إضافة الحقول).
    /// يمكن تمرير `chartContent` لاستبدال الرسم البياني الخطي الافتراضي بعرض مرئي مخصص
    /// (مثل نمط أهداب مايكلسون)، مع إمكانية ضبط أوزان التمدد (stretch) في العمود الأوسط.
    void build(const QString& diagramTitle, QWidget* canvas, const QString& chartTitle, const QString& hint,
               int controlColumnWidth = 330, int resultsColumnWidth = 290, QWidget* chartContent = nullptr,
               int diagramStretch = 3, int chartStretch = 2);
    /// تحديث عنواني لوحة الرسم التخطيطي ولوحة المخطط البياني (عند التبديل بين تبويبات التجربة).
    void retitle(const QString& diagramTitle, const QString& chartTitle);

    // دوال افتراضية نقية يجب على كل تجربة فرعية تنفيذها
    virtual ModelReport compute(const ReportContext& ctx) = 0; // تنفيذ الحسابات الفيزيائية وإرجاع التقرير
    virtual void updateCanvas() = 0;                           // تحديث لوحة الرسم التفاعلية
    virtual void resetFields() = 0;                            // إعادة ضبط القيم الافتراضية للحقول
    virtual QString runDescription() const = 0;                // صياغة وصف مختصر للتجربة عند تسجيلها في السجل
    /// يمكن إعادة تعريفها عندما تحتاج التجربة لتصدير بيانات إضافية تتجاوز المنحنى الأول المعروض.
    virtual DataSeries exportSeries(const ModelReport& model) const;

    /// تنفيذ الحساب وإعادة الرسم فوراً؛ بينما يستخدم السحب بالماوس scheduleApply() لدمج الأحداث في كل إطار.
    void apply(bool record) override;
    void reset() override;
    /// جدولة استدعاء واحد لدالة apply() كل 16 مللي ثانية أثناء السحب المستمر على اللوحة.
    void scheduleApply();
    /// تنفيذ التحديث المؤجل عند انتهاء مؤقت الإطار (16 ms).
    Q_SLOT void debounceApply();

    QVBoxLayout* m_fieldLayout = nullptr;        // التخطيط العمودي لحقول الإدخال
    QVBoxLayout* m_actionFooterLayout = nullptr; // التخطيط المخصص لأزرار الإجراءات السفلية
    ModeTabs* m_tabs = nullptr;                  // تبويبات أوضاع التجربة

protected:
    Panel* m_diagram;                          // لوحة الرسم التخطيطي (يمكن للصفحات الفرعية إضافة زر مساعدة إليها)
    bool m_reportPaused = false;               // راية تشير إلى أن آخر عملية compute() توقفت بسبب خطأ/شرط فيزيائي
private:
    void showChart(const ChartData& c);        // تحديث المخطط البياني الخطي
    Panel *m_controls, *m_chartPanel, *m_results;
    LineChart* m_chart;
    RegisterView *m_reg1, *m_reg2;
    NoticeCard *m_interpretation, *m_guard;    // بطاقتا التفسير الفيزيائي والتحذير/الإيقاف
    QList<QWidget*> m_pending;                 // عناصر تحكم مضافة قبل استدعاء build()
    QTimer* m_debounceTimer = nullptr;         // مؤقت دمج أحداث السحب (16 ms)
};

// ============================================================================
// 1. صفحة تجربة حلقات نيوتن (NewtonRingsPage)
// ============================================================================
class NewtonRingsPage : public ModelPage {
    Q_OBJECT
public:
    explicit NewtonRingsPage(AppContext* ctx, QWidget* parent = nullptr);
    // نبضة الشعاع في لوحة الرسم يتحكم بها Calculate/Stop؛ أما لمعان لوحة الحلقات فيتبع ظهورها بنفسه.
    bool hasExperimentMotion() const override { return true; }
protected:
    ModelReport compute(const ReportContext& ctx) override;
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    DataSeries exportSeries(const ModelReport& model) const override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    NewtonInput currentInput() const;
    UnitField *m_lambda, *m_radius, *m_order, *m_centralGap, *m_filmIndex;      // λ، نصف قطر التكور R، الرتبة m، الفجوة المركزية t₀، معامل انكسار الغشاء n
    UnitField *m_sigmaLambda, *m_sigmaRadius, *m_sigmaN;          // حقول عدم اليقين القياسي (1σ)
    QComboBox *m_lightSource = nullptr, *m_viewing;    // مصدر الضوء، وضع المشاهدة (منعكس/نافذ)
    QPushButton *m_presetAir, *m_presetWater, *m_presetOil, *m_presetTransmitted; // أزرار السيناريوهات الجاهزة
    bool m_syncing = false;                                       // لمنع التحديث المتداخل أثناء تطبيق السيناريوهات
    class NewtonCanvas* m_canvas;
    class NewtonRingsPanelWidget* m_ringPattern;
};

// ============================================================================
// 2. صفحة تجربة مقياس تداخل مايكلسون (MichelsonPage)
// ============================================================================
class MichelsonPage : public ModelPage {
    Q_OBJECT
public:
    explicit MichelsonPage(AppContext* ctx, QWidget* parent = nullptr);
    // نبضتا الشعاعين في لوحة الرسم يتحكم بهما Calculate/Stop.
    bool hasExperimentMotion() const override { return true; }
protected:
    ModelReport compute(const ReportContext& ctx) override;
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    // دوال مساعدة لإدارة حركة المرآة الخشنة والدقيقة وعداد الأهداب والمزامنة
    void setMirrorDisplacement(double displacementUm);
    void setMirrorComponents(int coarseNanometres, int fineTenthsNanometre);
    void syncMirrorSliders(double displacementUm);
    void recordMirrorTravel(double displacementUm);
    void resetFringeCounter(double referencePositionUm);
    void updateCounterReadout();
    void syncWavelengthSlider(double wavelengthNm);
    void updateSplitterReadout();
    void setScenarioPreset(double wavelengthNm, int coarseNanometres, int fineTenthsNanometre,
                           double coherenceLengthUm, int modeIndex, int solveFor);
    MichelsonInput currentInput() const;

    UnitField *m_lambda, *m_dx, *m_coherenceLength, *m_plateThickness, *m_plateIndex;
    UnitField *m_fringeCount, *m_viewAngle;
    UnitField *m_sigmaLambda = nullptr, *m_sigmaDx = nullptr, *m_sigmaN = nullptr, *m_sigmaFringeCount = nullptr;
    QComboBox* m_solveFor;
    QSlider *m_lambdaSlider, *m_dxSlider, *m_dxFineSlider, *m_nSlider, *m_tiltSlider, *m_balanceSlider;
    QComboBox *m_medium, *m_reference;
    ToggleBar* m_fringeZoom = nullptr;
    QLabel *m_balanceReadout = nullptr, *m_counterReadout = nullptr;
    QPushButton *m_measureLambda = nullptr;
    QPushButton *m_presetHeNe = nullptr, *m_presetSodium = nullptr, *m_presetWhite = nullptr;
    QPushButton *m_presetMeasureLambda = nullptr, *m_presetMeasureTravel = nullptr, *m_presetLigo = nullptr;
    // متغيرات تتبع المسافة المقطوعة واكتشاف عكس اتجاه حركة المرآة
    double m_measurementStartUm = 0.0;
    double m_accumulatedTravelUm = 0.0;
    double m_lastMirrorPositionUm = 0.0;
    int m_lastTravelDirection = 0;
    bool m_measurementReversed = false;
    bool m_syncing = false;
    class MichelsonCanvas* m_canvas;
    class MichelsonFringePatternWidget* m_fringePattern;
};

// ============================================================================
// 3. صفحة تجربة تداخل الأغشية الرقيقة (ThinFilmPage)
// ============================================================================
class ThinFilmPage : public ModelPage {
    Q_OBJECT
public:
    explicit ThinFilmPage(AppContext* ctx, QWidget* parent = nullptr);
    bool hasExperimentMotion() const override { return true; }
    /// يُرجع قيمة اللون السداسية ("#rrggbb") في تبويب "Colours"، ويكون فارغاً في التبويبات الأخرى.
    QString colourSwatch();
protected:
    ModelReport compute(const ReportContext& ctx) override;
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    QComboBox* m_lightSource = nullptr;
    UnitField *m_lambda, *m_n, *m_n2, *m_t, *m_theta;
    UnitField *m_sigmaLambda, *m_sigmaN, *m_sigmaN2, *m_sigmaT, *m_sigmaTheta;
    QPushButton *m_presetSoap, *m_presetOil, *m_presetTransmission, *m_presetSoapColours, *m_presetOilColours;
    bool m_syncing = false;
    QLabel* m_swatch = nullptr;                // عينة عرض اللون الناتج عن تداخل الطيف
    class ThinFilmCanvas* m_canvas;
};

// ============================================================================
// 4. صفحة تجربة محزوز الحيود (GratingPage)
// ============================================================================
class GratingPage : public ModelPage {
    Q_OBJECT
public:
    explicit GratingPage(AppContext* ctx, QWidget* parent = nullptr);
protected:
    ModelReport compute(const ReportContext& ctx) override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    QComboBox* m_lightSource = nullptr;
    UnitField *m_density, *m_lambda, *m_lambda2, *m_order, *m_slits;
    ToggleBar* m_lambda2On = nullptr;                               // المفتاح الرئيسي لتفعيل الطول الموجي الثاني λ₂ (الإيقاف يجعله 0)
    QWidget* m_uncertaintyPanel = nullptr;                          // لوحة عدم اليقين لتبويبي Transmission/Orders
    QWidget* m_resolutionUncertaintyPanel = nullptr;                // لوحة عدم اليقين لتبويب Resolution فقط
    UnitField *m_sigmaDensity, *m_sigmaLambda, *m_sigmaIncidence;   // 1σ على N و λ و θᵢ
    UnitField *m_sigmaResDensity, *m_sigmaResLambda;                // 1σ على N و λ في تبويب Resolution
    QComboBox* m_incidence;
    QPushButton *m_presetStandard, *m_presetHighDensity, *m_presetResolution;
    bool m_syncing = false;
    class GratingCanvas* m_canvas;
};

// ============================================================================
// 5. صفحة تجربة حيود الشق المفرد (SingleSlitPage)
// ============================================================================
class SingleSlitPage : public ModelPage {
    Q_OBJECT
public:
    explicit SingleSlitPage(AppContext* ctx, QWidget* parent = nullptr);
protected:
    ModelReport compute(const ReportContext& ctx) override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
private:
    UnitField *m_width, *m_lambda, *m_screen, *m_separation;        // عرض الشق a، λ، بُعد الشاشة L، المسافة d
    UnitField *m_sigmaWidth = nullptr, *m_sigmaLambda = nullptr;
    QComboBox *m_wave, *m_scale, *m_exactGeom;
    QComboBox* m_lightSource = nullptr;
    ToggleBar* m_showEnvelopeOnly;                                  // إظهار غلاف sinc² فقط دون أهداب الشق المزدوج
    ToggleBar* m_centralZoom;                                       // تكبير الهدبة المركزية
    ToggleBar* m_animateLight = nullptr;                            // تشغيل/إيقاف حركة الضوء
    QWidget* m_envelopeDiagramOptions = nullptr;
    QPushButton *m_presetStandard, *m_presetGeometry, *m_presetEnvelope;
    bool m_syncing = false;
    class SingleSlitCanvas* m_canvas;
};

// ============================================================================
// 6. صفحة تجربة قانون مالوس للاستقطاب (PolarizationPage)
// ============================================================================
class PolarizationPage : public ModelPage {
    Q_OBJECT
public:
    explicit PolarizationPage(AppContext* ctx, QWidget* parent = nullptr);
protected:
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    ModelReport compute(const ReportContext& ctx) override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    UnitField *m_intensity, *m_angle, *m_middleAngle, *m_plateAxis, *m_sigmaAngle;
    QComboBox *m_beam, *m_wavePlate;
    class PolarizationCanvas* m_canvas;
};

// ============================================================================
// 7. صفحة تجربة زاوية بروستر (BrewsterPage)
// ============================================================================
class BrewsterPage : public ModelPage {
    Q_OBJECT
public:
    explicit BrewsterPage(AppContext* ctx, QWidget* parent = nullptr);
    bool hasExperimentMotion() const override { return true; }
protected:
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    ModelReport compute(const ReportContext& ctx) override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    UnitField *m_n1, *m_n2, *m_incidence;
    UnitField *m_sigmaN1, *m_sigmaN2;
    class PolarizationCanvas* m_canvas;
};

} // namespace phy104

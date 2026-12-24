# Arabic glossary for physics terms and units

This is the shared glossary for the Arabic interface: the one place where the project decides how
a physics term, a unit or a recurring interface word is written in Arabic. The translations live in
the `translations` table of `data/content.sqlite3` (the `owner` column records which domain each
entry came from: `ui`, `content`, `lessons` or `core`).

`tests/test_data.cpp` (CTest `data_tests`) holds the catalog to the tables below:

- a form in the **Avoid** column must not appear in any translation, and
- a term in the **Arabic** column must still be used by at least one translation.

Words are compared as whole words, without diacritics, and without the definite article or a
leading و ب ك ل ف, so a banned form is caught in every spelling (`الموشور`, `بالموشور`, `موشورًا`).

## Conventions

- **One term, one Arabic rendering.** When an English term has more than one Arabic form in the
  sources, the form in the table wins; add the other forms to the Avoid column.
- **Diacritics only where they tell two words apart** (`المستقطِب` the polarizer, `مستقطب`
  polarized). The interface never depends on them for meaning.
- **The definite article is optional in a label** (`منشور رقيق`, `حلقات نيوتن`) and kept in a
  sentence (`يمر الشعاع عبر المنشور`).
- **Numbers, symbols and placeholders stay as they are**: Western digits, SI symbols, `%1`, `%2`.
- **Units** are spelled out in prose (`الطول الموجي بالنانومتر`) and written as symbols next to a
  number (`λ = 632.8 nm`, `أدخل d > 0 mm`). See the table at the end.
- **Punctuation** is Arabic: `،` `؛` `؟`, and the tanween is written before the alef (`أولًا`).

## Waves and interference

| English | Arabic | Avoid | Notes |
| --- | --- | --- | --- |
| Wavelength | الطول الموجي | | |
| Frequency | التردد | | |
| Speed | السرعة | | |
| Phase | الطور | | |
| Phase difference | فرق الطور | | |
| Phase reversal | تغير في الطور | انعكاس طور، انقلاب في الطور | The π shift on reflection; "phase shift" is the same phrase. |
| Intensity | الشدة | | |
| Amplitude | السعة | | |
| Wavefront | جبهات الموجة | | |
| Wavelet | المويجات | | |
| Coherent | مترابطة | | Agrees with the noun: ضوء مترابط، موجة مترابطة. |
| Coherence | الترابط | التماسك | The noun of Coherent above: coherence length is طول الترابط. |
| Monochromatic | أحادي اللون | | |
| Interference | التداخل | | |
| Constructive interference | التداخل البنّاء | | |
| Destructive interference | التداخل الهدّام | | |
| Fringe | الهدب | | Plural الأهداب. |
| Bright fringe | الهدب المضيء | | |
| Dark fringe | الهدب المظلم | | |
| Fringe spacing | التباعد بين الأهداب | المسافة بين الأهداب | |
| Fringe visibility | تباين الأهداب | | |
| Central maximum | الهدب المركزي المضيء | العظمى المركزية، العظمى المضيئة المركزية | The bright band between the first minima. |
| Path difference | فرق المسار | | |
| Optical path difference | فرق المسار البصري | | |

## Geometric optics

| English | Arabic | Avoid | Notes |
| --- | --- | --- | --- |
| Refraction | الانكسار | | |
| Reflection | الانعكاس | | |
| Total internal reflection | الانعكاس الكلي الداخلي | الانعكاس التام | Also for the abbreviation TIR. |
| Refractive index | معامل الانكسار | | |
| Snell's law | قانون سنيل | | |
| Critical angle | الزاوية الحرجة | | |
| Angle | الزاوية | | |
| Angle of incidence | زاوية السقوط | | |
| Angle of refraction | زاوية الانكسار | | |
| Normal | العمود المقام | | The perpendicular to the surface; "normal incidence" is السقوط العمودي. |
| Ray | الشعاع | | Plural الأشعة. |
| Beam | الحزمة | | |
| Principal ray | الأشعة الرئيسية | | |
| Marginal ray | الأشعة الهامشية | | |
| Lens | العدسة | | |
| Thin lens | العدسة الرقيقة | | |
| Thick lens | العدسة السميكة | | |
| Converging lens | عدسة مجمِّعة | | |
| Diverging lens | عدسة مفرِّقة | | |
| Mirror | المرآة | | |
| Concave mirror | مرآة مقعّرة | | |
| Convex mirror | مرآة محدّبة | | |
| Spherical mirror | مرآة كروية | | |
| Prism | المنشور | موشور، موشورات | Plural المنشورات. |
| Focal length | البعد البؤري | | |
| Focal point | البؤرة | | |
| Virtual image | صورة وهمية | صورة افتراضية، صورة خيالية | Also virtual space is حيز وهمي. |
| Focal plane | المستوى البؤري | | |
| Principal plane | المستوى الرئيسي | | Dual المستويان الرئيسيان. |
| Object | الجسم | | |
| Image | الصورة | | |
| Real image | صورة حقيقية | | |
| Virtual image | صورة وهمية | | |
| Object distance | بُعد الجسم | | |
| Image distance | بُعد الصورة | | |
| Screen distance | بُعد الشاشة | | |
| Distance | المسافة | | |
| Magnification | التكبير | | |
| Inverted | مقلوبة | | |
| Upright | معتدلة | | |
| Optical axis | المحور البصري | | |
| Aperture | الفتحة | | |
| Clear aperture | قطر الفتحة الصافية | | |
| Numerical aperture | الفتحة العددية | | |
| Thickness | السماكة | السمك | |
| Radius of curvature | نصف قطر تكور | | |
| Paraxial | المحورية | | Agrees with the noun: البؤرة المحورية، القدرة المحورية. |
| Sign convention | اصطلاح الإشارة | | |

## Polarization

| English | Arabic | Avoid | Notes |
| --- | --- | --- | --- |
| Polarization | الاستقطاب | | |
| Polarizer | المستقطِب | | The kasra tells it from مستقطب (polarized). |
| Analyzer | المحلِّل | | |
| Polarized | مستقطبة | | |
| Unpolarized | غير مستقطبة | | |
| s-polarized | مستقطب استقطابًا s | | Electric field perpendicular to the plane of incidence. |
| p-polarized | مستقطب استقطابًا p | | Electric field parallel to the plane of incidence. |
| Malus's law | قانون مالوس | | |
| Brewster's angle | زاوية بروستر | | |
| Fresnel reflection | انعكاس فرينل | | |
| Transmission axis | محوري النفاذ | | Dual of محور النفاذ. |

## Diffraction

| English | Arabic | Avoid | Notes |
| --- | --- | --- | --- |
| Diffraction | الحيود | | |
| Diffraction grating | محزوز الحيود | | |
| Grating | المحزوز | | |
| Slit | الشق | | Plural الشقوق. |
| Single slit | الشق الواحد | | |
| Double slit | الشق المزدوج | | |
| Slit width | عرض الشق | | |
| Slit separation | المسافة بين الشقين | | |
| Screen | الشاشة | | |
| Observation screen | شاشة الرصد | | |
| Order | الرتبة | | Plural الرتب. |
| Principal maxima | القمم الرئيسية | | |
| Line density | كثافة الخطوط | | |
| Resolving power | القدرة التحليلية | القدرة على التمييز | Also the "Resolution" tab of the grating. |
| Free spectral range | المدى الطيفي الحر | | |

## Thin films and interferometry

| English | Arabic | Avoid | Notes |
| --- | --- | --- | --- |
| Thin film | الغشاء الرقيق | | Plural الأغشية الرقيقة. |
| Film thickness | سماكة الغشاء | | |
| Substrate | الركيزة | | |
| Newton's rings | حلقات نيوتن | نيوتنة | |
| Michelson interferometer | مقياس تداخل ميكلسون | | |
| Beam splitter | مقسّم الحزمة | | |
| Compensator plate | صفيحة التعويض | | |
| Optical path | المسار البصري | | |

## Materials and dispersion

| English | Arabic | Avoid | Notes |
| --- | --- | --- | --- |
| Dispersion | التشتت | | |
| Chromatic dispersion | التشتت اللوني | | |
| Angular dispersion | التشتت الزاوي | | |
| Deviation | الانحراف | | |
| Minimum deviation | أقل انحراف | | |
| Apex angle | زاوية الرأس | | |
| Crown glass | زجاج التاج | زجاج تاجي، تاجي | Short label: تاج. |
| Flint glass | زجاج الصوان | زجاج صواني، صواني | Short label: صوان. |
| Heavy flint | زجاج الصوان الثقيل | | |
| Cauchy's law | قانون كوشي | | |
| Achromat | العدسات اللالونية | | |
| Aberration | الزيغ | | |
| Spherical aberration | الزيغ الكروي | | |
| Electric field | المجال الكهربائي | المجال الكهربي، كهربي | |
| Magnetic field | المجال المغناطيسي | | |
| Electromagnetic | كهرومغناطيسية | كهرمغناطيسية | Feminine, as in الموجات الكهرومغناطيسية. |

## Measurement and data

| English | Arabic | Avoid | Notes |
| --- | --- | --- | --- |
| Measurement | القياس | | Plural القياسات. |
| Uncertainty | عدم اليقين | الارتياب | |
| Standard uncertainty | عدم اليقين المعياري | | 1σ. |
| Input | المدخلات | | |
| Output | مجهول مطلوب حسابه | | The unknown that the Formula Solver solves for. |
| Result | النتيجة | | |
| Value | القيمة | | |
| Unit | الوحدة | | |
| Formula | المعادلة | | |
| Equation | المعادلة | | |
| Variable | المتغير | | |
| Constant | ثابت | | |
| Table | جدول | | |
| Row | صف | | |
| Column | عمود | | |
| Chart | رسم بياني | | |
| Curve | منحنى | | |
| Diagram | المخطط | | |
| Sweep | المسح | | |
| Data series | سلسلة البيانات | | |
| Register | السجل | | |
| Session | الجلسة | | |
| Notes | الملاحظات | | |
| Export | التصدير | | |
| Print | طباعة | | |
| Restore | استعادة | | |
| Report | التقرير | | |

## Names

| English | Arabic | Avoid | Notes |
| --- | --- | --- | --- |
| Snell | سنيل | | |
| Malus | مالوس | | |
| Brewster | بروستر | | |
| Fresnel | فرينل | | |
| Huygens | هويجنز | | |
| Newton | نيوتن | | |
| Young | يونغ | | |
| Michelson | ميكلسون | | |
| Fraunhofer | فراونهوفر | | |
| Rayleigh | رايلي | | |
| Cauchy | كوشي | | |
| Porro | بورو | | |
| Gauss | غاوس | | |

## Units

Units are written with their SI symbol next to a number and are spelled out in prose. This table
is for translators; it is not machine-checked, because the interface does not spell most units out.

| Quantity | Unit | Symbol | Notes |
| --- | --- | --- | --- |
| Length | متر | m | سنتيمتر (cm)، مليمتر (mm)، ميكرومتر (µm)، نانومتر (nm) |
| Angle | درجة | ° | راديان (rad) |
| Frequency | هرتز | Hz | |
| Energy | جول | J | إلكترون فولت (eV) |
| Power | واط | W | |
| Intensity | واط لكل متر مربع | W/m² | |
| Refractive index | بلا أبعاد | n | |

## Changing a term

1. Change the row in this file (the Arabic term, and every other form in the Avoid column).
2. Change the translations in the `translations` table of `data/content.sqlite3`:

   ```sh
   sqlite3 -readonly data/content.sqlite3 "SELECT key FROM translations WHERE translation LIKE '%الموشور%';"
   sqlite3 data/content.sqlite3 "UPDATE translations SET translation = '…' WHERE key = '…';"
   ```

3. Run the test suite; `data_tests` fails while a banned form is left or a listed term is no
   longer used.

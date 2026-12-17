(() => {
  const toggle = document.getElementById('language');
  if (!toggle) return;
  let lang = 'en';
  const render = () => {
    const arabic = lang === 'ar';
    document.documentElement.lang = lang;
    document.documentElement.dir = arabic ? 'rtl' : 'ltr';
    document.querySelectorAll('[data-en][data-ar]').forEach((element) => {
      const value = element.dataset[lang];
      // Only the fixed hero headings need a line break; all other copy is text.
      if (element.tagName === 'H1') {
        const parts = value.split('<br>');
        element.replaceChildren(document.createTextNode(parts[0]), document.createElement('br'), document.createTextNode(parts[1] || ''));
      } else element.textContent = value;
    });
    document.querySelectorAll('[data-guide]').forEach((link) => { link.href = `${lang}/${link.dataset.guide}.html`; });
    const guideIndex = document.querySelector('nav a[href$="/index.html"]');
    if (guideIndex) guideIndex.href = `${lang}/index.html`;
    toggle.textContent = arabic ? 'English' : 'العربية';
    toggle.setAttribute('aria-label', arabic ? 'Switch to English' : 'Switch to Arabic');
    document.querySelector('nav').setAttribute('aria-label', arabic ? 'التنقل الرئيسي' : 'Main navigation');
  };
  toggle.addEventListener('click', () => { lang = lang === 'en' ? 'ar' : 'en'; render(); });
})();

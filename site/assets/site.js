// waveod's website: the hero's pedal screens. The tabs pick a screen; without a choice they advance by themselves,
// each when the line under its tab has filled (site.css, the `fill` animation), paused while pointed at. Nothing
// moves on its own with reduced motion, and the first screen shows with no script at all.
(function () {
  const box = document.querySelector('[data-carousel]');
  if (!box) return;
  const tabs = [...box.querySelectorAll('[role="tab"]')];
  const slides = [...box.querySelectorAll('.slide')];
  const caps = [...box.querySelectorAll('.cap')];
  const still = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  let cur = 0;

  function show(i, focus) {
    cur = (i + tabs.length) % tabs.length;
    tabs.forEach((t, k) => {
      t.setAttribute('aria-selected', k === cur ? 'true' : 'false');
      t.tabIndex = k === cur ? 0 : -1;
    });
    slides.forEach((s, k) => s.classList.toggle('on', k === cur));
    caps.forEach((c, k) => c.classList.toggle('on', k === cur));
    const img = slides[cur].querySelector('img');
    if (img && img.loading === 'lazy') img.loading = 'eager';
    if (focus) tabs[cur].focus();
  }

  tabs.forEach((t, k) => {
    t.tabIndex = k === 0 ? 0 : -1;
    t.addEventListener('click', () => { box.classList.remove('auto'); show(k); });
    t.addEventListener('keydown', (e) => {
      if (e.key === 'ArrowRight' || e.key === 'ArrowLeft') {
        e.preventDefault();
        box.classList.remove('auto');
        show(cur + (e.key === 'ArrowRight' ? 1 : -1), true);
      }
    });
    t.addEventListener('animationend', () => { if (box.classList.contains('auto')) show(cur + 1); });
  });

  if (!still) {
    // start once the hero is on screen, so the first screen is seen in full
    new IntersectionObserver((entries, obs) => {
      if (entries[0].isIntersecting) { box.classList.add('auto'); obs.disconnect(); }
    }, { threshold: 0.4 }).observe(box);
  }
})();

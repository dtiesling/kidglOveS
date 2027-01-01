// The short clips play while they are in sight. Without this script they are still pictures.
const calm = matchMedia('(prefers-reduced-motion: reduce)').matches;
const seen = new IntersectionObserver(entries => {
  for (const { target: video, isIntersecting } of entries) {
    if (!isIntersecting) video.pause();
    else if (!video.dataset.stopped) video.play().catch(() => {});
  }
}, { threshold: 0.5 });

for (const video of document.querySelectorAll('.screen video')) {
  const button = video.nextElementSibling;
  const label = () => {
    button.textContent = video.paused ? 'Play' : 'Pause';
    button.setAttribute('aria-label', `${button.textContent}: ${video.getAttribute('aria-label')}`);
  };
  if (calm) video.dataset.stopped = 'yes';
  button.addEventListener('click', () => {
    if (video.paused) { delete video.dataset.stopped; video.play().catch(() => {}); }
    else { video.dataset.stopped = 'yes'; video.pause(); }
  });
  video.addEventListener('play', label);
  video.addEventListener('pause', label);
  label();
  button.hidden = false;
  seen.observe(video);
}

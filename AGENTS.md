# Notes for agents

## Keep the website up to date

`site/index.html` is the public page for kidglOveS. When you add, change or remove something a parent or
child would notice, update the page in the same pull request:

- **A new feature:** add it under the features, or to the text of the one it belongs to. Small things need no section of their own.
- **Consoles or devices:** change "What it plays" or "Supported devices", along with the README.
- **Installing, limits or known problems:** change "Install it" or "Good to know".
- **A screen that looks different:** the clips and pictures in `site/media` may show the old one. If you can't
  record new ones, say so in the pull request.

Only describe what works, and keep it in step with the README. The page is published as soon as it reaches `main`,
but its Download button gives people the latest release. Mark anything that is not released yet as coming in
the next version, and take the mark away when that version is released.

Changes nobody using the handheld would notice, such as refactoring, tests or build fixes, don't need this.

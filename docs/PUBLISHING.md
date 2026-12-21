# Publishing the learning guides

The source for the optional website is `docs/`. It uses GitHub Pages' Jekyll build: `index.html` is the landing page, `en/` and `ar/` contain Markdown guides, `_layouts/guide.html` wraps them, and `site/` contains the local stylesheet and language switcher.

To publish, a repository administrator must enable GitHub Pages and select the intended branch and `/docs` folder in the repository settings. Wait for the Pages build and check the resulting site; having these files in a branch does not by itself publish them. Project-site URLs have a repository-name prefix, so the layout uses Jekyll's `relative_url` filter and the landing page uses relative guide links. Do not hard-code a root-domain URL for local assets or guides.

For a local preview, install Ruby 3.3 or newer and Bundler, then use the checked-in `docs/Gemfile` (it pins the `github-pages` gem to v233):

```sh
cd docs
bundle install
bundle exec jekyll serve --source . --baseurl /Physics_Optical_Assistant
```

Visit the printed project-subpath URL, test both directions of the language switcher and both language indexes, and open each guide. The Pages workflow uses the same Gemfile to build and check generated links under a project subpath. A local preview does not replace browser review or verification of the repository's published Pages configuration.

The guide layout loads MathJax from jsDelivr to display equations, so equation rendering needs network access to that service. The LaTeX source remains in the Markdown files. The landing page and language switcher do not require that CDN. The scientific content and Arabic translations are drafts pending independent specialist review. The spherical-surface interface has passed Qt interaction tests in CI, but still needs independent visual, RTL and accessibility review. The Study Hub's photometry chapter remains in the application; it is not represented as an experiment page.

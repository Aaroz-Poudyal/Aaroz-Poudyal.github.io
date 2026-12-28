# Aaroz Poudyal's website

Open `docs/index.html` to see the site. To rebuild after a change, run `node build.mjs` (Node 18 or newer, nothing to install).

- **Photo:** save it as `src/img/Aaroz-Poudyal.jpg` (`.jpeg`, `.png` and `.webp` work too). Remove its location data first.
- **Add a code project:** copy a folder in `src/codes/`, edit `project.json`, and put the code in `files/`. It gets its own page and appears in the lists.
- **Add a page:** copy a file in `src/pages/` and edit the settings at the top. The menu and sitemap update themselves.
- **Colours:** change them at the top of `src/style.css`.

## Before going live

1. Set `siteUrl` in `site.config.json` to the real address, and `draft` to `false`. This turns on search indexing, canonical links and the sitemap.
2. Set `launchNote` if the 3D printing page should show a launch message.
3. Have a parent or guardian check the photo, full name, location and email address if the site's owner is under 18.
4. Run `node build.mjs`.

## Putting it on GitHub Pages

1. Create a public repository named `<your-username>.github.io`.
2. Upload everything in this folder, including `docs/`.
3. In the repository, open Settings, then Pages. Choose "Deploy from a branch", then `main` and `/docs`, and save.
4. The site address is `https://<your-username>.github.io`. Use that as `siteUrl`.

Everything in a public repository can be read by anyone, so don't upload private files.

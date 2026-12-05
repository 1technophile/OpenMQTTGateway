// docs/.vitepress/seo.mts
// Per-page SEO metadata: canonical URL, description, Open Graph / X card tags
// and schema.org JSON-LD with machine-readable dates.

import { execFileSync } from 'child_process'
import { readFileSync } from 'fs'
import { resolve } from 'path'
import type { HeadConfig, PageData } from 'vitepress'

export interface SeoOptions {
  /** Production origin, without trailing slash */
  hostname: string
  /** Docs source directory */
  srcDir: string
  siteName: string
  siteDescription: string
  /** Site-absolute path of the social preview image */
  image: string
  /** GitHub "owner/repo" */
  repo: string
  /** Sidebar, used to build the breadcrumb trail */
  sidebar: { text: string; link?: string; items?: { text: string; link: string }[] }[]
  /** Development docs (/dev/): kept out of search indexes */
  dev?: boolean
}

const DESCRIPTION_MAX = 155

const publisher = {
  '@type': 'Organization',
  name: 'Theengs',
  url: 'https://www.theengs.io'
}

// Page path relative to the site root
function pagePath(relativePath: string): string {
  return relativePath.replace(/(^|\/)index\.md$/, '$1').replace(/\.md$/, '.html')
}

function truncate(text: string): string {
  if (text.length <= DESCRIPTION_MAX) return text
  const cut = text.slice(0, DESCRIPTION_MAX - 1)
  const space = cut.lastIndexOf(' ')
  return (space > 0 ? cut.slice(0, space) : cut).replace(/[\s,;:.]+$/, '') + '…'
}

// First prose paragraph of the markdown source, as plain text
function describe(file: string): string | undefined {
  let src: string
  try {
    src = readFileSync(file, 'utf-8')
  } catch {
    return undefined
  }
  src = src
    .replace(/^---\n[\s\S]*?\n---\n/, '')
    .replace(/```[\s\S]*?```/g, '')
    .replace(/^:::.*$/gm, '')
    .replace(/<script[\s\S]*?<\/script>/g, '')
    .replace(/<style[\s\S]*?<\/style>/g, '')

  for (const block of src.split(/\n\s*\n/)) {
    if (/^\s*(#|\||[-*+] |\d+\. |>|<|!\[)/.test(block)) continue
    const text = block
      .replace(/!\[[^\]]*\]\([^)]*\)/g, '')
      .replace(/\[([^\]]*)\]\([^)]*\)/g, '$1')
      .replace(/<[^>]+>/g, '')
      .replace(/[*_`]/g, '')
      .replace(/\s+/g, ' ')
      .trim()
    if (text.length >= 50) return text
  }
  return undefined
}

// Date of the commit that introduced the page
function firstCommitDate(file: string): string | undefined {
  try {
    const out = execFileSync(
      'git',
      ['log', '--follow', '--diff-filter=A', '--format=%aI', '--', file],
      { encoding: 'utf-8', stdio: ['ignore', 'pipe', 'ignore'] }
    ).trim()
    const first = out.split('\n').pop()
    return first ? new Date(first).toISOString() : undefined
  } catch {
    return undefined
  }
}

function jsonLd(data: object): HeadConfig {
  return [
    'script',
    { type: 'application/ld+json' },
    JSON.stringify(data).replace(/</g, '\\u003c')
  ]
}

export function createSeo(options: SeoOptions) {
  const { hostname, siteName } = options
  const image = `${hostname}${options.image}`

  const pageUrl = (link: string) =>
    `${hostname}${link.endsWith('/') ? link : `${link}.html`}`

  // link -> breadcrumb entries below the home page. A section is part of the
  // trail only when it has a landing page of its own to link to.
  const label = (text: string) => text.replace(/^\d+\s*[-.]\s*/, '')
  const trail = new Map<string, { name: string; item: string }[]>()
  for (const section of options.sidebar) {
    const parents = section.link?.startsWith('/')
      ? [{ name: label(section.text), item: pageUrl(section.link) }]
      : []
    if (parents.length) trail.set(section.link!, parents)
    for (const item of section.items ?? []) {
      if (!item.link.startsWith('/') || item.link === section.link) continue
      trail.set(item.link, [...parents, { name: label(item.text), item: pageUrl(item.link) }])
    }
  }

  return function transformPageData(pageData: PageData) {
    if (pageData.isNotFound) return

    const path = pagePath(pageData.relativePath)
    const url = `${hostname}/${path}`
    const isHome = path === ''
    const file = resolve(options.srcDir, pageData.filePath)

    const description = truncate(
      pageData.frontmatter.description ||
        (isHome ? undefined : describe(file)) ||
        options.siteDescription
    )
    pageData.description = description

    const title = pageData.title || siteName
    const head: HeadConfig[] = [
      // Dev docs can hold pages that are not released yet, so they cannot
      // reliably point to a production equivalent: keep them out of the index
      // and leave out everything that refers to the production URL.
      ...(options.dev
        ? [['meta', { name: 'robots', content: 'noindex, follow' }] as HeadConfig]
        : [
            ['link', { rel: 'canonical', href: url }] as HeadConfig,
            ['meta', { property: 'og:url', content: url }] as HeadConfig
          ]),
      ['meta', { property: 'og:type', content: isHome ? 'website' : 'article' }],
      ['meta', { property: 'og:site_name', content: siteName }],
      ['meta', { property: 'og:title', content: title }],
      ['meta', { property: 'og:description', content: description }],
      ['meta', { property: 'og:image', content: image }],
      ['meta', { name: 'twitter:card', content: 'summary' }],
      ['meta', { name: 'twitter:title', content: title }],
      ['meta', { name: 'twitter:description', content: description }],
      ['meta', { name: 'twitter:image', content: image }]
    ]

    if (options.dev) {
      // No structured data on pages that are not indexed
    } else if (isHome) {
      head.push(
        jsonLd({
          '@context': 'https://schema.org',
          '@graph': [
            {
              '@type': 'WebSite',
              name: siteName,
              url: `${hostname}/`,
              description,
              publisher
            },
            {
              '@type': 'SoftwareSourceCode',
              name: siteName,
              description,
              url: `${hostname}/`,
              codeRepository: `https://github.com/${options.repo}`,
              programmingLanguage: 'C++',
              runtimePlatform: 'ESP32, ESP8266',
              license: 'https://www.gnu.org/licenses/gpl-3.0.html',
              image
            }
          ]
        })
      )
    } else {
      const dateModified = pageData.lastUpdated
        ? new Date(pageData.lastUpdated).toISOString()
        : undefined
      const datePublished = firstCommitDate(file)

      if (datePublished) {
        head.push(['meta', { property: 'article:published_time', content: datePublished }])
      }
      if (dateModified) {
        head.push(['meta', { property: 'article:modified_time', content: dateModified }])
      }

      const crumbs = [
        { name: siteName, item: `${hostname}/` },
        ...(trail.get(`/${path.replace(/\.html$/, '')}`) ?? [{ name: title, item: url }])
      ].map((crumb, i) => ({ '@type': 'ListItem', position: i + 1, ...crumb }))

      head.push(
        jsonLd({
          '@context': 'https://schema.org',
          '@graph': [
            {
              '@type': 'TechArticle',
              headline: title,
              description,
              url,
              mainEntityOfPage: url,
              image,
              inLanguage: 'en',
              ...(datePublished && { datePublished }),
              ...(dateModified && { dateModified }),
              author: publisher,
              publisher
            },
            { '@type': 'BreadcrumbList', itemListElement: crumbs }
          ]
        })
      )
    }

    pageData.frontmatter.head = [...(pageData.frontmatter.head ?? []), ...head]
  }
}

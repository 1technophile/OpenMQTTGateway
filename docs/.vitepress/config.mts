// docs/.vitepress/config.mts
import { defineConfig } from 'vitepress'
import { resolve, dirname } from 'path'
import { fileURLToPath } from 'url'
import llmstxt from 'vitepress-plugin-llms'
import { commonNav, commonHead } from './commonConfig.mts'
import { createSeo } from './seo.mts'

const __dirname = dirname(fileURLToPath(import.meta.url))

// Load metadata with override support
import defaults from './defaults.json'
let meta = { ...defaults }
try {
  const overrides = await import('./meta.json')
  meta = { ...meta, ...overrides.default }
} catch {
  console.warn('meta.json not found or not valid. Using default configuration.')
}

const siteName = 'OpenMQTTGateway'
const siteDescription = 'Open-source MQTT gateway firmware for ESP32 and ESP8266: bridge BLE, 433/868/915MHz RF, infrared and LoRa devices to Home Assistant, OpenHAB and more.'
const docsDir = resolve(__dirname, '..')

const isDev = meta.mode === 'dev'
// Internal documents, not published
const srcExclude = ['superpowers/**']

const sidebar = [
  { text: 'What is it for', link: '/' },
  { text: 'Getting Started', link: '/getting-started' },
  {
    text: '1 - Prerequisites',
    collapsed: true,
    items: [
      { text: 'Devices', link: '/prerequisites/devices' },
      { text: 'Board', link: '/prerequisites/board' },
      { text: 'Parts', link: '/prerequisites/parts' },
      { text: 'Broker', link: '/prerequisites/broker' },
      { text: 'Controller', link: '/prerequisites/controller' }
    ]
  },
  {
    text: '2 - Upload',
    collapsed: true,
    link: '/upload/',
    items: [
      { text: '1. Web installer (easiest)', link: '/upload/web-install' },
      { text: '2. Ready-to-go binaries', link: '/upload/binaries' },
      { text: '3. Build from source', link: '/upload/builds' },
      { text: 'Configuration portal', link: '/upload/portal' },
      { text: 'Portal HTTP API', link: '/upload/portal-api' },
      { text: 'Advanced Configuration', link: '/upload/advanced-configuration' },
      { text: 'Troubleshoot', link: '/upload/troubleshoot' }
    ]
  },
  {
    text: '3 - Hardware setup',
    collapsed: true,
    items: [
      { text: 'RF', link: '/setitup/rf' },
      { text: 'BLE', link: '/setitup/ble' },
      { text: 'IR', link: '/setitup/ir' },
      { text: 'LoRa', link: '/setitup/lora' },
      { text: 'Dimplex Connex', link: '/setitup/connex' },
      { text: 'GSM', link: '/setitup/gsm' },
      { text: 'Serial', link: '/setitup/serial' },
      { text: 'Sensors', link: '/setitup/sensors' },
      { text: 'Actuators', link: '/setitup/actuators' }
    ]
  },
  {
    text: '4 - Use',
    collapsed: true,
    items: [
      { text: 'RF', link: '/use/rf' },
      { text: 'BLE', link: '/use/ble' },
      { text: 'IR', link: '/use/ir' },
      { text: 'LoRa', link: '/use/lora' },
      { text: 'GSM', link: '/use/gsm' },
      { text: 'Serial', link: '/use/serial' },
      { text: 'RFM69', link: '/use/rfm69' },
      { text: 'Sensors', link: '/use/sensors' },
      { text: 'Actuators', link: '/use/actuators' },
      { text: 'Boards', link: '/use/boards' },
      { text: 'Displays', link: '/use/displays' },
      { text: 'Gateway', link: '/use/gateway' },
      { text: 'WebUI', link: '/use/webui' }
    ]
  },
  {
    text: '5 - Integrate',
    collapsed: true,
    items: [
      { text: 'OpenHAB 2', link: '/integrate/openhab2' },
      { text: 'OpenHAB 3', link: '/integrate/openhab3' },
      { text: 'Home Assistant', link: '/integrate/home_assistant' },
      { text: 'Node-RED', link: '/integrate/node_red' },
      { text: 'AWS IoT', link: '/integrate/aws_iot' },
      { text: 'Jeedom', link: '/integrate/jeedom' }
    ]
  },
  {
    text: '6 - Participate',
    collapsed: true,
    link: '/participate/',
    items: [
      { text: 'Contributor Quick Start', link: '/participate/quick_start' },
      { text: 'Support', link: '/participate/support' },
      { text: 'Development', link: '/participate/development' },
      { text: 'Adding Protocols', link: '/participate/adding-protocols' },
      { text: 'Community', link: '/participate/community' },
      { text: 'License', link: meta.url_license_file }
    ]
  }
]

export default defineConfig({
  title: meta.title,
  titleTemplate: `:title | ${siteName}`,
  description: siteDescription,
  base: meta.url_prefix as '/' | `/${string}/`,
  outDir: resolve(__dirname, '../../', meta.dest),
  // Internal working documents, not part of the published site
  srcExclude,
  head: commonHead,
  ignoreDeadLinks: [
    /localhost/,
    /LoraTemperature/
  ],
  lastUpdated: true,
  markdown: {
    lineNumbers: true
  },
  themeConfig: {
    siteTitle: 'OpenMQTTGateway',
    // @ts-expect-error custom fields consumed by index.md to render the dev-version banner
    mode: meta.mode,
    // @ts-expect-error
    version: meta.version,
    // @ts-expect-error
    repo: meta.theme_config_repo,
    nav: commonNav,
    socialLinks: [
      { icon: 'github', link: `https://github.com/${meta.theme_config_repo}` }
    ],
    editLink: {
      pattern: `https://github.com/${meta.theme_config_repo}/edit/development/docs/:path`
    },
    sidebar: sidebar,
    search: {
      provider: 'local'
    }
  },
  // Sitemap and llms.txt describe the production site only: dev docs (/dev/)
  // are not indexed, see seo.mts
  ...(isDev ? {} : { sitemap: { hostname: meta.hostname } }),
  transformPageData: createSeo({
    hostname: meta.hostname,
    srcDir: docsDir,
    siteName,
    siteDescription,
    image: '/img/OpenMQTTGateway.png',
    repo: meta.repo,
    sidebar,
    dev: isDev
  }),
  vite: {
    publicDir: '.vitepress/public',
    // llms.txt, llms-full.txt and a markdown copy of each page, for AI crawlers
    plugins: isDev ? [] : [llmstxt({ domain: meta.hostname, ignoreFiles: srcExclude })]
  }
})

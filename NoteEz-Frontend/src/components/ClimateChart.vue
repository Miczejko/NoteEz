<script setup>
import { ref, computed, watch, onMounted, onUnmounted } from 'vue'
import { useDevicesStore } from '../stores/devices'

// Historia temperatury i wilgotnosci jednego urzadzenia: dwa wykresy liniowe (SVG, bez bibliotek)
// ze wspolna osia czasu i wspolnym kursorem po najechaniu/dotknieciu.
const props = defineProps({
  deviceId: { type: String, required: true },
})

const devicesStore = useDevicesStore()

const RANGES = [
  { key: '24h', label: '24 h', hours: 24 },
  { key: '7d', label: '7 dni', hours: 24 * 7 },
  { key: '14d', label: '14 dni', hours: 24 * 14 }, // backend: ClimateReadingService.MaxHistoryDays
]
// przerwa w danych dluzsza niz to = linia jest przerywana (urzadzenie bylo wylaczone / bez WiFi)
const GAP_MS = 45 * 60 * 1000

const range = ref('24h')
const points = ref([])
const loading = ref(false)
const error = ref(null)
const hoverIndex = ref(null)
const loadedAt = ref(Date.now()) // prawy koniec osi czasu = chwila pobrania danych

const wrap = ref(null)
const width = ref(600)
const HEIGHT = 140
const PAD = { top: 10, right: 10, bottom: 22, left: 40 }
let resizeObserver = null

async function load() {
  loading.value = true
  error.value = null
  hoverIndex.value = null
  try {
    const hours = RANGES.find((r) => r.key === range.value).hours
    const to = new Date()
    loadedAt.value = to.getTime()
    const from = new Date(to.getTime() - hours * 3600 * 1000)
    const data = await devicesStore.fetchClimateHistory(props.deviceId, from, to)
    points.value = data.map((p) => ({ ...p, t: new Date(p.measuredAt).getTime() }))
  } catch (e) {
    error.value = e.response?.data?.message || 'Nie udało się pobrać historii'
  } finally {
    loading.value = false
  }
}

onMounted(() => {
  load()
  resizeObserver = new ResizeObserver(([entry]) => {
    width.value = Math.max(280, Math.floor(entry.contentRect.width))
  })
  if (wrap.value) resizeObserver.observe(wrap.value)
})
onUnmounted(() => resizeObserver?.disconnect())
watch(range, load)
watch(() => props.deviceId, load)

const timeDomain = computed(() => {
  const hours = RANGES.find((r) => r.key === range.value).hours
  const to = loadedAt.value
  return [to - hours * 3600 * 1000, to]
})

function xOf(t) {
  const [t0, t1] = timeDomain.value
  return PAD.left + ((t - t0) / (t1 - t0)) * (width.value - PAD.left - PAD.right)
}

// Buduje dane jednego wykresu: os Y (z marginesem), sciezke SVG z przerwami, podpisy osi.
function buildSeries(key, minSpan) {
  const vals = points.value.map((p) => p[key])
  if (!vals.length) return null
  let lo = Math.min(...vals)
  let hi = Math.max(...vals)
  if (hi - lo < minSpan) {
    const mid = (hi + lo) / 2
    lo = mid - minSpan / 2
    hi = mid + minSpan / 2
  }
  const pad = (hi - lo) * 0.1
  lo -= pad
  hi += pad
  const yOf = (v) => PAD.top + (1 - (v - lo) / (hi - lo)) * (HEIGHT - PAD.top - PAD.bottom)

  let d = ''
  points.value.forEach((p, i) => {
    const gap = i === 0 || p.t - points.value[i - 1].t > GAP_MS
    d += `${gap ? 'M' : 'L'}${xOf(p.t).toFixed(1)},${yOf(p[key]).toFixed(1)}`
  })

  const ticks = [hi - pad, (hi + lo) / 2, lo + pad].map((v) => ({ v, y: yOf(v) }))
  const avg = vals.reduce((a, b) => a + b, 0) / vals.length
  return { d, yOf, ticks, min: Math.min(...vals), max: Math.max(...vals), avg }
}

const temp = computed(() => buildSeries('temperatureC', 2))
const hum = computed(() => buildSeries('humidityPct', 10))

const xTicks = computed(() => {
  const [t0, t1] = timeDomain.value
  const n = width.value < 420 ? 3 : 5
  const long = range.value !== '24h'
  return Array.from({ length: n }, (_, i) => {
    const t = t0 + ((t1 - t0) * i) / (n - 1)
    const d = new Date(t)
    const label = long
      ? d.toLocaleDateString('pl-PL', { day: 'numeric', month: 'short' })
      : d.toLocaleTimeString('pl-PL', { hour: '2-digit', minute: '2-digit' })
    return { x: xOf(t), label, anchor: i === 0 ? 'start' : i === n - 1 ? 'end' : 'middle' }
  })
})

function onPointer(e) {
  if (!points.value.length) return
  const rect = e.currentTarget.getBoundingClientRect()
  const x = ((e.clientX - rect.left) / rect.width) * width.value
  let best = 0
  let bestDist = Infinity
  points.value.forEach((p, i) => {
    const dist = Math.abs(xOf(p.t) - x)
    if (dist < bestDist) {
      bestDist = dist
      best = i
    }
  })
  hoverIndex.value = best
}

const hovered = computed(() => (hoverIndex.value == null ? null : points.value[hoverIndex.value]))

function formatPointTime(t) {
  return new Date(t).toLocaleString('pl-PL', { day: 'numeric', month: 'short', hour: '2-digit', minute: '2-digit' })
}

defineExpose({ reload: load })
</script>

<template>
  <div class="climate-chart">
    <div class="chart-toolbar">
      <div class="range-switch" role="tablist">
        <button
          v-for="r in RANGES"
          :key="r.key"
          class="btn btn-sm"
          :class="range === r.key ? 'btn-primary' : 'btn-ghost'"
          role="tab"
          :aria-selected="range === r.key"
          @click="range = r.key"
        >
          {{ r.label }}
        </button>
      </div>
    </div>

    <div ref="wrap" class="chart-wrap">
      <div v-if="loading" class="chart-msg">Ładowanie historii…</div>
      <div v-else-if="error" class="chart-msg error-msg">{{ error }}</div>
      <div v-else-if="!points.length" class="chart-msg">Brak pomiarów w tym okresie.</div>
      <template v-else>
        <div
          v-for="s in [
            { key: 'temp', title: 'Temperatura', unit: '°C', data: temp, cls: 'line-temp', dec: 1 },
            { key: 'hum', title: 'Wilgotność', unit: '%', data: hum, cls: 'line-hum', dec: 0 },
          ]"
          :key="s.key"
          class="series"
        >
          <div class="series-head">
            <span class="series-title">{{ s.title }}</span>
            <span class="series-stats">
              min {{ s.data.min.toFixed(s.dec) }}{{ s.unit }} · śr. {{ s.data.avg.toFixed(s.dec) }}{{ s.unit }} ·
              max {{ s.data.max.toFixed(s.dec) }}{{ s.unit }}
            </span>
          </div>
          <svg
            :viewBox="`0 0 ${width} ${HEIGHT}`"
            :width="width"
            :height="HEIGHT"
            class="chart-svg"
            @pointermove="onPointer"
            @pointerdown="onPointer"
            @pointerleave="hoverIndex = null"
          >
            <g class="grid">
              <line
                v-for="tick in s.data.ticks"
                :key="tick.v"
                :x1="PAD.left"
                :x2="width - PAD.right"
                :y1="tick.y"
                :y2="tick.y"
              />
            </g>
            <text
              v-for="tick in s.data.ticks"
              :key="`l${tick.v}`"
              :x="PAD.left - 6"
              :y="tick.y + 4"
              text-anchor="end"
              class="axis-label"
            >
              {{ tick.v.toFixed(s.dec) }}
            </text>
            <text
              v-for="tick in xTicks"
              :key="`x${tick.x}`"
              :x="tick.x"
              :y="HEIGHT - 6"
              :text-anchor="tick.anchor"
              class="axis-label"
            >
              {{ tick.label }}
            </text>
            <path :d="s.data.d" :class="['line', s.cls]" />
            <template v-if="hovered">
              <line
                :x1="xOf(hovered.t)"
                :x2="xOf(hovered.t)"
                :y1="PAD.top"
                :y2="HEIGHT - PAD.bottom"
                class="cursor"
              />
              <circle
                :cx="xOf(hovered.t)"
                :cy="s.data.yOf(s.key === 'temp' ? hovered.temperatureC : hovered.humidityPct)"
                r="4"
                :class="['dot', s.cls]"
              />
            </template>
          </svg>
        </div>
        <!-- Pod wykresami i ze stala wysokoscia: pojawienie sie napisu nie przesuwa wykresu pod palcem -->
        <div class="hover-info" aria-live="polite">
          <template v-if="hovered">
            {{ formatPointTime(hovered.t) }} · <strong>{{ hovered.temperatureC.toFixed(1) }}°C</strong> ·
            <strong>{{ hovered.humidityPct.toFixed(0) }}%</strong>
          </template>
        </div>
      </template>
    </div>
  </div>
</template>

<style scoped>
.climate-chart {
  display: flex;
  flex-direction: column;
  gap: 0.75rem;
  min-width: 0;
}

.chart-toolbar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 0.75rem;
  flex-wrap: wrap;
}

.range-switch {
  display: flex;
  gap: 0.375rem;
}

.hover-info {
  min-height: 1.25rem;
  line-height: 1.25rem;
  margin-top: -0.5rem;
  text-align: center;
  white-space: nowrap;
  font-size: 0.8125rem;
  color: var(--color-text-muted);
  font-variant-numeric: tabular-nums;
}

.chart-wrap {
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 1rem;
}

.chart-msg {
  padding: 2rem 0;
  text-align: center;
  color: var(--color-text-muted);
  font-size: 0.875rem;
}

.series-head {
  display: flex;
  justify-content: space-between;
  gap: 0.5rem;
  flex-wrap: wrap;
  font-size: 0.8125rem;
  margin-bottom: 0.25rem;
}

.series-title {
  font-weight: 600;
}

.series-stats {
  color: var(--color-text-muted);
  font-variant-numeric: tabular-nums;
}

.chart-svg {
  display: block;
  max-width: 100%;
  touch-action: pan-y;
}

.grid line {
  stroke: var(--color-border);
  stroke-width: 1;
}

.axis-label {
  fill: var(--color-text-muted);
  font-size: 10px;
}

.line {
  fill: none;
  stroke-width: 2;
  stroke-linejoin: round;
  stroke-linecap: round;
}

.line-temp {
  stroke: var(--color-primary);
}

.line-hum {
  stroke: var(--color-accent-mint);
}

.cursor {
  stroke: var(--color-text-muted);
  stroke-dasharray: 3 3;
}

.dot {
  stroke-width: 2;
  fill: var(--color-bg);
}
</style>

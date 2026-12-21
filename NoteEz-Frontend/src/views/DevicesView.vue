<script setup>
import { ref, onMounted, onUnmounted, computed, watch } from 'vue'
import { useDevicesStore } from '../stores/devices'
import AppLayout from '../components/AppLayout.vue'
import ToolbarIcon from '../components/ToolbarIcon.vue'
import ClimateChart from '../components/ClimateChart.vue'

const devicesStore = useDevicesStore()

const pairingLoading = ref(false)
const revokingId = ref(null)
const now = ref(Date.now())
let clock = null
let climatePoll = null

// ---- odczyty temperatury/wilgotnosci ----
const SELECTED_KEY = 'noteez.climateDeviceId'
const CLIMATE_POLL_MS = 60 * 1000
// urzadzenie wysyla paczke co godzine - dopiero po wyraznie dluzszej ciszy ostrzegamy
const STALE_MS = 2 * 60 * 60 * 1000

const selectedId = ref(localStorage.getItem(SELECTED_KEY))
const showHistory = ref(false)
const chart = ref(null)

// aktywne urzadzenia najpierw; odwolane tylko jesli maja jakies pomiary (latestClimate to obiekt
// dopiero po pobraniu i tylko gdy urzadzenie cos wyslalo) - inaczej kazde parowanie dokladaloby panel
const climateDevices = computed(() =>
  devicesStore.devices
    .filter((d) => !d.revoked || devicesStore.latestClimate[d.id])
    .sort((a, b) => Number(a.revoked) - Number(b.revoked)),
)
const selectedDevice = computed(() => climateDevices.value.find((d) => d.id === selectedId.value) || null)
const selectedLatest = computed(() => (selectedId.value ? devicesStore.latestClimate[selectedId.value] : undefined))

watch(climateDevices, (list) => {
  if (list.length && !list.some((d) => d.id === selectedId.value)) {
    selectedId.value = list[0].id
  }
})
watch(selectedId, (id) => {
  if (id) localStorage.setItem(SELECTED_KEY, id)
})

async function refreshLatestClimate() {
  await Promise.allSettled(devicesStore.devices.map((d) => devicesStore.fetchLatestClimate(d.id)))
}

onMounted(async () => {
  clock = setInterval(() => {
    now.value = Date.now()
  }, 1000)
  climatePoll = setInterval(refreshLatestClimate, CLIMATE_POLL_MS)
  try {
    await devicesStore.fetchAll()
    await refreshLatestClimate()
  } catch {
    // blad pokazuje devicesStore.error
  }
})

onUnmounted(() => {
  clearInterval(clock)
  clearInterval(climatePoll)
})

function timeAgo(dateStr) {
  const sec = Math.max(0, Math.floor((now.value - new Date(dateStr).getTime()) / 1000))
  if (sec < 60) return 'przed chwilą'
  const min = Math.floor(sec / 60)
  if (min < 60) return `${min} min temu`
  const h = Math.floor(min / 60)
  if (h < 24) return `${h} h temu`
  return `${Math.floor(h / 24)} dni temu`
}

function isStale(reading) {
  return reading && now.value - new Date(reading.measuredAt).getTime() > STALE_MS
}

function shortTemp(deviceId) {
  const r = devicesStore.latestClimate[deviceId]
  return r ? `${r.temperatureC.toFixed(1)}°C` : '—'
}

const deletingId = ref(null)

async function handleDeletePermanently(device) {
  const name = device.name || 'Bez nazwy'
  if (!confirm(`Usunąć urządzenie „${name}” razem z całą historią pomiarów? Tej operacji nie można cofnąć.`)) return
  deletingId.value = device.id
  try {
    await devicesStore.deletePermanently(device.id)
  } finally {
    deletingId.value = null
  }
}

async function refreshSelected() {
  await devicesStore.fetchLatestClimate(selectedId.value)
  chart.value?.reload()
}

const secondsLeft = computed(() => {
  if (!devicesStore.pairing) return 0
  const diff = Math.floor((new Date(devicesStore.pairing.expiresAt).getTime() - now.value) / 1000)
  return Math.max(0, diff)
})

const isExpired = computed(() => devicesStore.pairing && secondsLeft.value === 0)

function formatCountdown(sec) {
  const m = Math.floor(sec / 60)
  const s = sec % 60
  return `${m}:${s.toString().padStart(2, '0')}`
}

function formatDate(dateStr) {
  if (!dateStr) return '—'
  return new Date(dateStr).toLocaleDateString('pl-PL', {
    day: 'numeric',
    month: 'short',
    year: 'numeric',
    hour: '2-digit',
    minute: '2-digit',
  })
}

async function handlePairing() {
  pairingLoading.value = true
  try {
    await devicesStore.startPairing()
  } finally {
    pairingLoading.value = false
  }
}

async function handleRevoke(deviceId) {
  revokingId.value = deviceId
  try {
    await devicesStore.revoke(deviceId)
  } finally {
    revokingId.value = null
  }
}
</script>

<template>
  <AppLayout>
    <div class="devices-page">
      <div class="page-header">
        <div class="page-header-title">
          <router-link :to="{ name: 'notes' }" class="btn btn-ghost btn-sm back-btn">← Powrót</router-link>
          <h1>Urządzenia</h1>
        </div>
        <button class="btn btn-primary" :disabled="pairingLoading" @click="handlePairing">
          {{ pairingLoading ? 'Generowanie…' : '+ Sparuj urządzenie' }}
        </button>
      </div>

      <div v-if="devicesStore.pairing" class="pairing-card card">
        <span class="section-title">Kod parowania</span>
        <div class="pairing-code" :class="{ expired: isExpired }">{{ devicesStore.pairing.code }}</div>
        <p v-if="!isExpired" class="pairing-hint">
          Wpisz ten kod na ekranie konfiguracji ESP32. Kod wygaśnie za
          <strong>{{ formatCountdown(secondsLeft) }}</strong>.
        </p>
        <p v-else class="pairing-hint expired-hint">Kod wygasł. Wygeneruj nowy.</p>
        <button class="btn btn-ghost btn-sm" @click="devicesStore.clearPairing">Zamknij</button>
      </div>

      <div v-if="climateDevices.length" class="devices-section">
        <span class="section-title">Odczyty z czujnika</span>

        <!-- wybor urzadzenia - tylko gdy jest wiecej niz jedno -->
        <div v-if="climateDevices.length > 1" class="device-picker" role="tablist">
          <button
            v-for="device in climateDevices"
            :key="device.id"
            class="picker-item card"
            :class="{ active: device.id === selectedId, revoked: device.revoked }"
            role="tab"
            :aria-selected="device.id === selectedId"
            @click="selectedId = device.id"
          >
            <span class="picker-name">{{ device.name || 'Bez nazwy' }}</span>
            <span class="picker-temp">{{ shortTemp(device.id) }}</span>
          </button>
        </div>

        <div v-if="selectedDevice" class="climate-card card">
          <div class="climate-head">
            <div class="device-name-row">
              <span class="device-name">{{ selectedDevice.name || 'Bez nazwy' }}</span>
              <span v-if="selectedDevice.revoked" class="badge badge-revoked">Odwołane</span>
            </div>
            <div class="climate-actions">
              <button
                v-if="selectedDevice.revoked"
                class="btn btn-danger btn-sm"
                :disabled="deletingId === selectedDevice.id"
                @click="handleDeletePermanently(selectedDevice)"
              >
                {{ deletingId === selectedDevice.id ? 'Usuwanie…' : 'Usuń z historią' }}
              </button>
              <button v-else class="btn btn-ghost btn-sm" title="Odśwież" @click="refreshSelected">Odśwież</button>
            </div>
          </div>

          <div v-if="selectedLatest === undefined" class="state-msg">Ładowanie odczytu…</div>
          <div v-else-if="selectedLatest === null" class="climate-empty">
            To urządzenie nie wysłało jeszcze żadnego pomiaru. ESP32 wysyła paczkę pomiarów co godzinę.
          </div>
          <template v-else>
            <div class="climate-values">
              <div class="climate-value">
                <span class="value-label">Temperatura</span>
                <span class="value-big temp">{{ selectedLatest.temperatureC.toFixed(1) }}<small>°C</small></span>
              </div>
              <div class="climate-value">
                <span class="value-label">Wilgotność</span>
                <span class="value-big hum">{{ selectedLatest.humidityPct.toFixed(0) }}<small>%</small></span>
              </div>
              <div v-if="selectedLatest.batteryPercent != null" class="climate-value">
                <span class="value-label">Bateria</span>
                <span class="value-big battery">{{ selectedLatest.batteryPercent }}<small>%</small></span>
              </div>
            </div>
            <div class="climate-meta" :class="{ stale: isStale(selectedLatest) }">
              Pomiar {{ timeAgo(selectedLatest.measuredAt) }} ({{ formatDate(selectedLatest.measuredAt) }})
              <span v-if="isStale(selectedLatest)"> · brak nowych danych - sprawdź zasilanie i WiFi urządzenia</span>
            </div>
          </template>

          <button
            class="btn btn-outline btn-sm history-toggle"
            :aria-expanded="showHistory"
            @click="showHistory = !showHistory"
          >
            <span class="chevron" :class="{ open: showHistory }"><ToolbarIcon name="chevron-down" /></span>
            {{ showHistory ? 'Ukryj historię' : 'Pokaż historię' }}
          </button>
          <ClimateChart v-if="showHistory" ref="chart" :device-id="selectedDevice.id" />
        </div>
      </div>

      <div class="devices-section">
        <span class="section-title">Sparowane urządzenia</span>

        <div v-if="devicesStore.loading" class="state-msg">Ładowanie urządzeń…</div>
        <div v-else-if="devicesStore.error" class="state-msg error-msg">{{ devicesStore.error }}</div>
        <div v-else-if="!devicesStore.devices.length" class="empty-state card">
          <span class="empty-icon"><ToolbarIcon name="device" /></span>
          <p>Brak sparowanych urządzeń. Sparuj swoje ESP32!</p>
        </div>
        <div v-else class="devices-list">
          <div
            v-for="device in devicesStore.devices"
            :key="device.id"
            class="device-card card"
            :class="{ 'device-revoked': device.revoked }"
          >
            <div class="device-info">
              <div class="device-name-row">
                <span class="device-icon"><ToolbarIcon name="device" /></span>
                <span class="device-name">{{ device.name || 'Bez nazwy' }}</span>
                <span v-if="device.revoked" class="badge badge-revoked">Odwołane</span>
                <span v-else class="badge badge-active">Aktywne</span>
              </div>
              <div class="device-meta">
                <span>Sparowano: {{ formatDate(device.pairedAt) }}</span>
                <span>Ostatnio aktywne: {{ formatDate(device.lastSeenAt) }}</span>
              </div>
            </div>
            <button
              v-if="!device.revoked"
              class="btn btn-danger btn-sm"
              :disabled="revokingId === device.id"
              @click="handleRevoke(device.id)"
            >
              {{ revokingId === device.id ? 'Odwoływanie…' : 'Odwołaj' }}
            </button>
            <button
              v-else
              class="btn btn-ghost btn-sm"
              :disabled="deletingId === device.id"
              @click="handleDeletePermanently(device)"
            >
              {{ deletingId === device.id ? 'Usuwanie…' : 'Usuń' }}
            </button>
          </div>
        </div>
      </div>
    </div>
  </AppLayout>
</template>

<style scoped>
.devices-page {
  display: flex;
  flex-direction: column;
  gap: 1.5rem;
}

.page-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 1rem;
  flex-wrap: wrap;
}

.page-header-title {
  display: flex;
  align-items: center;
  gap: 0.75rem;
}

.page-header h1 {
  font-size: 1.5rem;
  color: var(--color-primary);
}

.back-btn {
  flex-shrink: 0;
}

.pairing-card {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 0.5rem;
  padding: 1.5rem;
  text-align: center;
}

.pairing-code {
  font-size: 2.25rem;
  font-weight: 700;
  letter-spacing: 0.2em;
  color: var(--color-primary);
  font-variant-numeric: tabular-nums;
}

.pairing-code.expired {
  color: var(--color-danger);
}

.pairing-hint {
  font-size: 0.875rem;
  color: var(--color-text-muted);
}

.expired-hint {
  color: var(--color-danger);
}

.devices-section {
  display: flex;
  flex-direction: column;
  gap: 0.75rem;
}

.device-picker {
  display: flex;
  gap: 0.5rem;
  flex-wrap: wrap;
}

.picker-item {
  display: flex;
  flex-direction: column;
  align-items: flex-start;
  gap: 0.125rem;
  padding: 0.625rem 1rem;
  min-width: 8rem;
  cursor: pointer;
  border: 1px solid var(--color-border);
  color: var(--color-text);
  font: inherit;
  text-align: left;
}

.picker-item.active {
  border-color: var(--color-primary);
}

.picker-item.revoked {
  opacity: 0.6;
}

.picker-name {
  font-weight: 600;
  font-size: 0.875rem;
}

.picker-temp {
  color: var(--color-primary);
  font-variant-numeric: tabular-nums;
}

.climate-card {
  display: flex;
  flex-direction: column;
  gap: 1rem;
  padding: 1.25rem;
  min-width: 0;
}

.climate-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 0.75rem;
}

.climate-actions {
  display: flex;
  gap: 0.5rem;
}

.climate-empty {
  color: var(--color-text-muted);
  font-size: 0.875rem;
}

.climate-values {
  display: flex;
  gap: 2rem;
  flex-wrap: wrap;
}

.climate-value {
  display: flex;
  flex-direction: column;
  gap: 0.125rem;
}

.value-label {
  font-size: 0.75rem;
  color: var(--color-text-muted);
  text-transform: uppercase;
  letter-spacing: 0.05em;
}

.value-big {
  font-size: 2.25rem;
  font-weight: 700;
  line-height: 1.1;
  font-variant-numeric: tabular-nums;
}

.value-big small {
  font-size: 1rem;
  font-weight: 500;
  margin-left: 0.125rem;
  color: var(--color-text-muted);
}

.value-big.temp {
  color: var(--color-primary);
}

.value-big.hum {
  color: var(--color-accent-mint);
}

.value-big.battery {
  color: var(--color-text);
}

.climate-meta {
  font-size: 0.8125rem;
  color: var(--color-text-muted);
}

.climate-meta.stale {
  color: var(--color-danger);
}

.history-toggle {
  align-self: flex-start;
  display: inline-flex;
  align-items: center;
  gap: 0.375rem;
}

.chevron {
  display: inline-flex;
  transition: transform 0.15s ease;
}

.chevron.open {
  transform: rotate(180deg);
}

.devices-list {
  display: flex;
  flex-direction: column;
  gap: 0.75rem;
}

.device-card {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 1rem;
  padding: 1rem 1.25rem;
  flex-wrap: wrap;
}

.device-revoked {
  opacity: 0.6;
}

.device-info {
  display: flex;
  flex-direction: column;
  gap: 0.375rem;
  min-width: 0;
}

.device-name-row {
  display: flex;
  align-items: center;
  gap: 0.5rem;
  flex-wrap: wrap;
}

.device-icon {
  display: inline-flex;
}

.device-name {
  font-weight: 600;
}

.device-meta {
  display: flex;
  gap: 1rem;
  flex-wrap: wrap;
  font-size: 0.8125rem;
  color: var(--color-text-muted);
}

.badge {
  font-size: 0.75rem;
  padding: 0.2rem 0.625rem;
  border-radius: 999px;
  font-weight: 600;
}

.badge-active {
  background: rgba(153, 209, 156, 0.2);
  color: var(--celadon);
}

.badge-revoked {
  background: rgba(224, 118, 110, 0.15);
  color: var(--color-danger);
}

.empty-state {
  text-align: center;
  padding: 3rem 1.5rem;
  color: var(--color-text-muted);
}

.empty-icon {
  display: flex;
  justify-content: center;
  margin-bottom: 0.75rem;
}

.empty-icon :deep(svg) {
  width: 3rem;
  height: 3rem;
}

.state-msg {
  text-align: center;
  padding: 2rem;
  color: var(--color-text-muted);
}

@media (max-width: 640px) {
  .page-header h1 {
    font-size: 1.25rem;
  }

  .pairing-code {
    font-size: 1.75rem;
  }

  .climate-values {
    gap: 1.25rem;
  }

  .value-big {
    font-size: 1.75rem;
  }

  .device-card {
    flex-direction: column;
    align-items: stretch;
  }
}
</style>

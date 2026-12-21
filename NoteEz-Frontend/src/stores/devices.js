import { defineStore } from 'pinia'
import { ref } from 'vue'
import api from '../api/client'

export const useDevicesStore = defineStore('devices', () => {
  const devices = ref([])
  const pairing = ref(null) // { code, expiresAt }
  const loading = ref(false)
  const error = ref(null)

  async function fetchAll() {
    loading.value = true
    error.value = null
    try {
      const { data } = await api.get('/devices')
      devices.value = data
    } catch (e) {
      error.value = e.response?.data || 'Nie udało się pobrać urządzeń'
      throw e
    } finally {
      loading.value = false
    }
  }

  async function startPairing() {
    error.value = null
    try {
      const { data } = await api.post('/devices/pair-init')
      pairing.value = data
      return data
    } catch (e) {
      error.value = e.response?.data || 'Nie udało się wygenerować kodu parowania'
      throw e
    }
  }

  function clearPairing() {
    pairing.value = null
  }

  async function revoke(deviceId) {
    await api.delete(`/devices/${deviceId}`)
    const idx = devices.value.findIndex((d) => d.id === deviceId)
    if (idx !== -1) {
      devices.value[idx] = { ...devices.value[idx], revoked: true }
    }
  }

  // trwale usuwa ODWOLANE urzadzenie razem z historia pomiarow (backend zwraca 409 dla aktywnego)
  async function deletePermanently(deviceId) {
    await api.delete(`/devices/${deviceId}/permanent`)
    devices.value = devices.value.filter((d) => d.id !== deviceId)
    const rest = { ...latestClimate.value }
    delete rest[deviceId]
    latestClimate.value = rest
  }

  // ---- odczyty temperatury/wilgotnosci z ESP32 (ClimateReadings) ----
  const latestClimate = ref({}) // deviceId -> { measuredAt, temperatureC, humidityPct, ... } | null

  async function fetchLatestClimate(deviceId) {
    const res = await api.get(`/devices/${deviceId}/climate/latest`)
    // 204 = urzadzenie jeszcze nic nie wyslalo
    latestClimate.value = { ...latestClimate.value, [deviceId]: res.status === 204 ? null : res.data }
    return latestClimate.value[deviceId]
  }

  async function fetchClimateHistory(deviceId, from, to) {
    const { data } = await api.get(`/devices/${deviceId}/climate`, {
      params: { from: from.toISOString(), to: to.toISOString() },
    })
    return data
  }

  function $reset() {
    latestClimate.value = {}
    devices.value = []
    pairing.value = null
    loading.value = false
    error.value = null
  }

  return {
    devices,
    pairing,
    loading,
    error,
    fetchAll,
    startPairing,
    clearPairing,
    revoke,
    deletePermanently,
    latestClimate,
    fetchLatestClimate,
    fetchClimateHistory,
    $reset,
  }
})

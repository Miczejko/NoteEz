<script setup>
import { ref, computed, onMounted, watch } from 'vue'
import { useRoute } from 'vue-router'
import { useBudgetStore } from '../stores/budget'
import { useGroupsStore } from '../stores/groups'
import AppLayout from '../components/AppLayout.vue'
import ToolbarIcon from '../components/ToolbarIcon.vue'

// "tag" to wartosc domyslna nadawana przez backend, gdy kategoria nie ma wybranej ikony
// (BudgetService.CreateCategoryAsync) - traktujemy ja jako sentinel "brak ikony, pokaz kropke koloru".
const NO_ICON = 'tag'
const CATEGORY_ICONS = [
  'shopping-cart', 'home', 'car', 'food', 'heart', 'gift', 'plane', 'book',
  'paw', 'briefcase', 'piggy-bank', 'repeat', 'phone', 'bolt', 'wallet', 'bell',
]

const route = useRoute()
const budgetStore = useBudgetStore()
const groupsStore = useGroupsStore()

// ?groupId=... -> budzet grupowy, brak parametru -> budzet osobisty zalogowanego usera
const groupId = computed(() => route.query.groupId || null)
const group = computed(() => groupsStore.groups.find((g) => g.id === groupId.value))

// Kategorie wybiera sie z listy (datalist) albo po prostu wpisuje nowa nazwe -
// resolveCategoryId zamienia wpisany tekst na istniejace id albo tworzy nowa kategorie.
async function resolveCategoryId(name) {
  const trimmed = (name || '').trim()
  if (!trimmed) return null
  const existing = budgetStore.categories.find((c) => c.name.toLowerCase() === trimmed.toLowerCase())
  if (existing) return existing.id
  const created = await budgetStore.createCategory(groupId.value, { name: trimmed })
  return created.id
}

const receiptFileInput = ref(null)
const scanning = ref(false)
const scanError = ref(null)
const scanResult = ref(null) // ReceiptScanResultDto z backendu, dopoki uzytkownik nie zatwierdzi/odrzuci
// Edytowalna kopia scanResult.categories: [{ checked, categoryName, amount, items: [nazwy], isNew }]
// categoryName: dopasowana kategoria / propozycja modelu / pusty string (uzytkownik uzupelnia).
const scanRows = ref([])
const scanDate = ref(new Date().toISOString().slice(0, 10))
const scanSubmitting = ref(false)

function openReceiptPicker() {
  receiptFileInput.value?.click()
}

async function handleReceiptSelected(event) {
  const file = event.target.files?.[0]
  event.target.value = '' // pozwala wybrac ten sam plik ponownie
  if (!file) return

  scanning.value = true
  scanError.value = null
  try {
    const result = await budgetStore.scanReceipt(file, groupId.value)
    scanResult.value = result
    scanRows.value = result.categories.map((c) => {
      const existing = c.categoryId && budgetStore.categories.find((x) => x.id === c.categoryId)
      return {
        checked: true,
        categoryName: existing?.name || c.suggestedName || '',
        amount: Math.round(c.total * 100) / 100,
        items: c.items,
        // true -> kategoria jeszcze nie istnieje, powstanie dopiero po zatwierdzeniu
        isSuggested: !existing && !!c.suggestedName,
      }
    })
    // Data z paragonu bywa zle odczytana - zawsze edytowalna, z dzisiejsza data jako fallback.
    scanDate.value = result.date || new Date().toISOString().slice(0, 10)
  } catch (e) {
    scanError.value = e.response?.data?.error || 'Nie udało się odczytać paragonu.'
  } finally {
    scanning.value = false
  }
}

function closeScanPanel() {
  scanResult.value = null
  scanRows.value = []
  scanError.value = null
}

// Wiersz jest gotowy do dodania, gdy zaznaczony, ma kategorie i dodatnia kwote.
function isScanRowValid(r) {
  return r.checked && r.categoryName.trim() && Number(r.amount) > 0
}

const scanValidRows = computed(() => scanRows.value.filter(isScanRowValid))

async function handleAddScannedItems() {
  const toAdd = scanValidRows.value
  if (!toAdd.length) return

  scanSubmitting.value = true
  try {
    // Sekwencyjnie: resolveCategoryId tworzy nowa kategorie tylko raz, gdy dwa wiersze maja te sama nowa nazwe.
    for (const row of toAdd) {
      const categoryId = await resolveCategoryId(row.categoryName)
      await budgetStore.createEntry(groupId.value, {
        categoryId,
        type: 'Expense',
        amount: Number(row.amount),
        // backend: Description max 500 znakow
        description: row.items.join(', ').slice(0, 500),
        date: scanDate.value,
      })
    }
    await loadMonthData()
    closeScanPanel()
  } finally {
    scanSubmitting.value = false
  }
}

const now = new Date()
const viewYear = ref(now.getFullYear())
const viewMonth = ref(now.getMonth() + 1) // 1-12

// 'month' - nawigacja miesiacami, 'all' - caly czas, 'custom' - rowny zakres dat z inputow ponizej.
const rangeMode = ref('month')
const customFrom = ref('')
const customTo = ref('')
const customRangeEditing = ref(true)

const MONTH_NAMES = [
  'Styczeń', 'Luty', 'Marzec', 'Kwiecień', 'Maj', 'Czerwiec',
  'Lipiec', 'Sierpień', 'Wrzesień', 'Październik', 'Listopad', 'Grudzień',
]

const monthLabel = computed(() => `${MONTH_NAMES[viewMonth.value - 1]} ${viewYear.value}`)

function pad(n) {
  return String(n).padStart(2, '0')
}

// Zakres dat w zaleznosci od trybu (undefined od/do gdy "Wszystkie" - wtedy backend nie filtruje).
const monthRange = computed(() => {
  if (rangeMode.value === 'custom') {
    return { from: customFrom.value || undefined, to: customTo.value || undefined }
  }
  if (rangeMode.value === 'all') return { from: undefined, to: undefined }
  const from = `${viewYear.value}-${pad(viewMonth.value)}-01`
  const lastDay = new Date(viewYear.value, viewMonth.value, 0).getDate()
  const to = `${viewYear.value}-${pad(viewMonth.value)}-${pad(lastDay)}`
  return { from, to }
})

function prevMonth() {
  if (viewMonth.value === 1) {
    viewMonth.value = 12
    viewYear.value -= 1
  } else {
    viewMonth.value -= 1
  }
}

function nextMonth() {
  if (viewMonth.value === 12) {
    viewMonth.value = 1
    viewYear.value += 1
  } else {
    viewMonth.value += 1
  }
}

function goToCurrentMonth() {
  viewYear.value = now.getFullYear()
  viewMonth.value = now.getMonth() + 1
  rangeMode.value = 'month'
}

function setRangeMode(mode) {
  rangeMode.value = mode
  if (mode === 'custom' && !(customFrom.value && customTo.value)) customRangeEditing.value = true
}

const listMode = ref('entries') // 'entries' | 'recurring' | 'categories'

function applyCustomRange() {
  if (!customFrom.value || !customTo.value) return
  rangeMode.value = 'custom'
  customRangeEditing.value = false
  loadMonthData()
}

function editCustomRange() {
  customRangeEditing.value = true
}

const showAddForm = ref(false)
const submitting = ref(false)
const formError = ref(null)
const pendingRecurringId = ref(null)

const form = ref({
  type: 'Expense',
  categoryName: '',
  amount: '',
  description: '',
  date: new Date().toISOString().slice(0, 10),
})

const showRecurringForm = ref(false)
const recurringSubmitting = ref(false)
const editingRecurringId = ref(null)
const recurringForm = ref({
  type: 'Expense',
  categoryName: '',
  amount: '',
  description: '',
  frequency: 'Monthly',
  nextDueDate: new Date().toISOString().slice(0, 10),
})

// Edycja kategorii: edytowany wiersz trzyma wlasna kopie pol, reszta listy pozostaje nietknieta.
const editingCategoryId = ref(null)
const categoryEditForm = ref({ name: '', icon: '', color: '' })
const categorySubmitting = ref(null) // id kategorii w trakcie zapisu/usuwania, do blokady przyciskow
const categoryActionError = ref(null)

async function loadAll() {
  await Promise.all([
    budgetStore.fetchCategories(groupId.value),
    budgetStore.fetchRecurring(groupId.value),
    budgetStore.fetchDueSoon(groupId.value),
    loadMonthData(),
  ])
}

// Cykliczne wpisy i kategorie nie zaleza od wybranego miesiaca - odswiezamy tylko
// wpisy i statystyki, zeby przelaczanie miesiecy bylo szybkie.
async function loadMonthData() {
  const { from, to } = monthRange.value
  await Promise.all([
    budgetStore.fetchEntries(groupId.value, { from, to }),
    budgetStore.fetchStats(groupId.value, { from, to }),
  ])
}

onMounted(() => {
  if (groupId.value) groupsStore.fetchGroups()
  loadAll()
})

// Filtr kategorii dziala po stronie klienta na juz pobranych wpisach (miesiac / "Wszystkie").
// Pusty string = wszystkie kategorie.
const filterCategoryId = ref('')

const filteredEntries = computed(() =>
  filterCategoryId.value
    ? budgetStore.entries.filter((e) => e.categoryId === filterCategoryId.value)
    : budgetStore.entries,
)

// Bilans widocznych wpisow (przychody - wydatki) - przydatny po zawezeniu do jednej kategorii.
const filteredBalance = computed(() =>
  filteredEntries.value.reduce((sum, e) => sum + (e.type === 'Income' ? e.amount : -e.amount), 0),
)

// Kategorie z innej puli (inna grupa / budzet osobisty) nie istnieja po przelaczeniu - zerujemy filtr.
watch(groupId, () => {
  filterCategoryId.value = ''
})

// Kolor liczony z hasha ID kategorii - uzywany jako fallback, gdy BudgetCategory.Color
// jest pustym stringiem (sentinel "kolor automatyczny", patrz CreateCategoryAsync w backendzie).
// Ten sam kolor za kazdym razem dla danej kategorii, rozny dla roznych kategorii, bez konfiguracji.
function hashColor(categoryId) {
  let hash = 0
  for (let i = 0; i < categoryId.length; i++) {
    hash = (hash * 31 + categoryId.charCodeAt(i)) | 0
  }
  const hue = Math.abs(hash) % 360
  return `hsl(${hue}, 62%, 52%)`
}

// Kolor jawnie ustawiony w edycji ma pierwszenstwo; pusty string -> kolor z hasha.
function resolveCategoryColor(category) {
  if (!category) return '#79c7c5'
  return category.color || hashColor(category.id)
}

function colorForCategory(categoryId) {
  return resolveCategoryColor(budgetStore.categories.find((c) => c.id === categoryId))
}

function iconForCategory(categoryId) {
  const category = budgetStore.categories.find((c) => c.id === categoryId)
  return category?.icon
}

// "tag" (sentinel braku ikony) i kazda nierozpoznana nazwa -> pokazujemy kropke koloru zamiast ikony.
function hasIcon(iconName) {
  return !!iconName && iconName !== NO_ICON && CATEGORY_ICONS.includes(iconName)
}

// <input type="color"> wymaga zawsze jakiejs wartosci hex, wiec gdy categoryEditForm.color
// jest pustym stringiem ("automatyczny") pokazujemy w nim aktualny kolor z hasha - ale sam
// zapis koloru (""} zostaje nietkniety, dopoki uzytkownik faktycznie nie wybierze koloru w pickerze.
const categoryEditDisplayColor = computed({
  get: () => categoryEditForm.value.color || hashColor(editingCategoryId.value || ''),
  set: (val) => {
    categoryEditForm.value.color = val
  },
})

function setCategoryColorAuto() {
  categoryEditForm.value.color = ''
}

const categoryBreakdown = computed(() => {
  if (!budgetStore.stats) return []
  const totalExpense = budgetStore.stats.totalExpense
  if (!totalExpense) return []

  return budgetStore.stats.byCategory
    .filter((c) => c.totalExpense > 0)
    .map((c) => {
      return {
        categoryId: c.categoryId,
        name: c.categoryName,
        expense: c.totalExpense,
        percent: (c.totalExpense / totalExpense) * 100,
        color: colorForCategory(c.categoryId),
        icon: iconForCategory(c.categoryId),
      }
    })
    .sort((a, b) => b.expense - a.expense)
})

watch(groupId, loadAll)
watch([viewYear, viewMonth, rangeMode], loadMonthData)

function openAddForm() {
  pendingRecurringId.value = null
  form.value = { type: 'Expense', categoryName: '', amount: '', description: '', date: new Date().toISOString().slice(0, 10) }
  showAddForm.value = true
}

// Klikniecie w baner "nadchodzi" otwiera ten sam formularz, ale wypelniony danymi
// z cyklicznego wpisu - uzytkownik moze je poprawic przed zatwierdzeniem.
function openAddFormFromRecurring(r) {
  pendingRecurringId.value = r.id
  form.value = {
    type: r.type,
    categoryName: r.categoryName,
    amount: String(r.amount),
    description: r.description || '',
    date: new Date().toISOString().slice(0, 10),
  }
  showAddForm.value = true
}

async function handleSubmit() {
  formError.value = null
  if (!form.value.categoryName.trim()) {
    formError.value = 'Wybierz lub wpisz kategorię.'
    return
  }
  if (!form.value.amount || Number(form.value.amount) <= 0) {
    formError.value = 'Podaj kwotę większą od zera.'
    return
  }

  submitting.value = true
  try {
    if (pendingRecurringId.value) {
      await budgetStore.confirmRecurring(pendingRecurringId.value, {
        amount: Number(form.value.amount),
        description: form.value.description || null,
        date: form.value.date,
      })
      // Zatwierdzenie przesuwa NextDueDate po stronie backendu - doczytaj swiezy stan,
      // zeby lista cyklicznych wpisow nie pokazywala nieaktualnej daty.
      await budgetStore.fetchRecurring(groupId.value)
    } else {
      const categoryId = await resolveCategoryId(form.value.categoryName)
      await budgetStore.createEntry(groupId.value, {
        categoryId,
        type: form.value.type,
        amount: Number(form.value.amount),
        description: form.value.description || null,
        date: form.value.date,
      })
    }
    // Przeladuj z filtrem miesiaca (nie samo fetchStats bez zakresu) - nowy wpis moglby
    // miec date spoza aktualnie ogladanego miesiaca, lokalny unshift w store tego nie wie.
    await loadMonthData()
    pendingRecurringId.value = null
    form.value.amount = ''
    form.value.description = ''
    showAddForm.value = false
  } catch (e) {
    formError.value = e.response?.data?.error || 'Nie udało się dodać wpisu.'
  } finally {
    submitting.value = false
  }
}

async function handleDelete(entryId) {
  await budgetStore.deleteEntry(entryId)
  await budgetStore.fetchStats(groupId.value, monthRange.value)
}

async function handleCreateRecurring() {
  if (!recurringForm.value.categoryName.trim() || !recurringForm.value.amount) return
  recurringSubmitting.value = true
  try {
    const categoryId = await resolveCategoryId(recurringForm.value.categoryName)
    if (editingRecurringId.value) {
      await budgetStore.updateRecurring(editingRecurringId.value, {
        categoryId,
        type: recurringForm.value.type,
        amount: Number(recurringForm.value.amount),
        description: recurringForm.value.description || null,
        frequency: recurringForm.value.frequency,
        nextDueDate: recurringForm.value.nextDueDate,
        isActive: true,
      })
    } else {
      await budgetStore.createRecurring(groupId.value, {
        categoryId,
        type: recurringForm.value.type,
        amount: Number(recurringForm.value.amount),
        description: recurringForm.value.description || null,
        frequency: recurringForm.value.frequency,
        nextDueDate: recurringForm.value.nextDueDate,
      })
    }
    await budgetStore.fetchDueSoon(groupId.value)
    closeRecurringForm()
  } finally {
    recurringSubmitting.value = false
  }
}

function openEditRecurringForm(r) {
  editingRecurringId.value = r.id
  recurringForm.value = {
    type: r.type,
    categoryName: r.categoryName,
    amount: String(r.amount),
    description: r.description || '',
    frequency: r.frequency,
    nextDueDate: r.nextDueDate,
  }
  showRecurringForm.value = true
}

function closeRecurringForm() {
  showRecurringForm.value = false
  editingRecurringId.value = null
  recurringForm.value = {
    type: 'Expense',
    categoryName: '',
    amount: '',
    description: '',
    frequency: 'Monthly',
    nextDueDate: new Date().toISOString().slice(0, 10),
  }
}

async function handleDeleteRecurring(id) {
  await budgetStore.deleteRecurring(id)
}

function openEditCategoryForm(c) {
  editingCategoryId.value = c.id
  categoryActionError.value = null
  categoryEditForm.value = { name: c.name, icon: c.icon || '', color: c.color || '' }
}

function closeEditCategoryForm() {
  editingCategoryId.value = null
  categoryActionError.value = null
}

async function handleUpdateCategory() {
  if (!categoryEditForm.value.name.trim()) return
  categorySubmitting.value = editingCategoryId.value
  categoryActionError.value = null
  try {
    await budgetStore.updateCategory(editingCategoryId.value, {
      name: categoryEditForm.value.name.trim(),
      icon: categoryEditForm.value.icon || null,
      // "" (automatyczny kolor) musi dojsc do backendu jako pusty string, nie null -
      // null znaczy dla backendu "nie zmieniaj", "" znaczy "wroc do liczonego z hasha".
      color: categoryEditForm.value.color,
    })
    closeEditCategoryForm()
  } catch (e) {
    categoryActionError.value = e.response?.data?.error || 'Nie udało się zapisać kategorii.'
  } finally {
    categorySubmitting.value = null
  }
}

async function handleDeleteCategory(id) {
  categorySubmitting.value = id
  categoryActionError.value = null
  try {
    await budgetStore.deleteCategory(id)
  } catch (e) {
    categoryActionError.value = e.response?.data?.error || 'Nie udało się usunąć kategorii.'
  } finally {
    categorySubmitting.value = null
  }
}

function formatAmount(amount, currency) {
  return `${Number(amount).toFixed(2)} ${currency}`
}

function formatDate(dateStr) {
  return new Date(dateStr).toLocaleDateString('pl-PL', { day: 'numeric', month: 'short', year: 'numeric' })
}
</script>

<template>
  <AppLayout>
    <div class="budget-page">
      <div class="page-header">
        <div class="page-header-title">
          <router-link
            :to="groupId ? { name: 'group-detail', params: { id: groupId } } : { name: 'notes' }"
            class="btn btn-ghost btn-sm back-btn"
          >← Powrót</router-link>
          <h1>{{ group ? `Budżet grupy: ${group.name}` : 'Mój budżet' }}</h1>
        </div>
        <div class="page-header-actions">
          <input
            ref="receiptFileInput"
            type="file"
            accept="image/jpeg,image/png,image/webp"
            hidden
            @change="handleReceiptSelected"
          />
          <button class="btn btn-ghost" :disabled="scanning" @click="openReceiptPicker">
            {{ scanning ? 'Skanowanie…' : '📷 Skanuj paragon' }}
          </button>
          <button class="btn btn-primary" @click="showAddForm ? (showAddForm = false) : openAddForm()">
            {{ showAddForm ? 'Anuluj' : '+ Dodaj wpis' }}
          </button>
        </div>
      </div>

      <p v-if="scanError" class="state-msg error-msg">{{ scanError }}</p>

      <datalist id="budget-category-options">
        <option v-for="c in budgetStore.categories" :key="c.id" :value="c.name" />
      </datalist>

      <div v-if="scanResult && !scanRows.length" class="add-form card scan-result">
        <h3>Wynik skanowania paragonu</h3>
        <p class="state-msg error-msg">
          Nie udało się rozpoznać żadnych pozycji na zdjęciu - upewnij się, że to wyraźne zdjęcie
          całego paragonu i spróbuj ponownie.
        </p>
        <button class="btn btn-ghost" @click="closeScanPanel">Zamknij</button>
      </div>

      <div v-else-if="scanResult" class="add-form card scan-result">
        <h3>Wynik skanowania paragonu{{ scanResult.merchant ? ` - ${scanResult.merchant}` : '' }}</h3>
        <p v-if="scanResult.amountsMismatch" class="state-msg error-msg">
          Suma pozycji nie zgadza się z sumą na paragonie - sprawdź kwoty przed dodaniem.
        </p>

        <div class="form-row">
          <input v-model="scanDate" type="date" class="input-field" />
        </div>

        <ul class="scan-items-list">
          <li v-for="(row, idx) in scanRows" :key="idx" class="scan-row">
            <div class="scan-item-row">
              <input type="checkbox" v-model="row.checked" />
              <input
                v-model="row.categoryName"
                type="text"
                list="budget-category-options"
                class="input-field"
                placeholder="Kategoria (wybierz lub wpisz nową)…"
              />
              <input v-model="row.amount" type="number" min="0" step="0.01" class="input-field scan-amount" placeholder="Kwota" />
            </div>
            <p class="scan-row-items">
              <span v-if="row.isSuggested" class="scan-badge">propozycja nowej kategorii</span>
              {{ row.items.join(', ') }}
            </p>
          </li>
        </ul>

        <div class="form-row">
          <button class="btn btn-accent" :disabled="scanSubmitting || !scanValidRows.length" @click="handleAddScannedItems">
            {{ scanSubmitting ? 'Dodawanie…' : 'Dodaj zaznaczone kategorie' }}
          </button>
          <button class="btn btn-ghost" @click="closeScanPanel">Anuluj</button>
        </div>
      </div>

      <div class="range-bar">
        <div class="range-switch">
          <button class="range-switch-btn" :class="{ active: rangeMode === 'month' }" @click="setRangeMode('month')">Miesiąc</button>
          <button class="range-switch-btn" :class="{ active: rangeMode === 'all' }" @click="setRangeMode('all')">Wszystkie</button>
          <button class="range-switch-btn" :class="{ active: rangeMode === 'custom' }" @click="setRangeMode('custom')">Zakres</button>
        </div>

        <div v-if="rangeMode === 'month'" class="month-nav">
          <button class="btn btn-ghost btn-sm" @click="prevMonth" aria-label="Poprzedni miesiąc">‹</button>
          <button class="btn btn-ghost btn-sm month-label" @click="goToCurrentMonth">{{ monthLabel }}</button>
          <button class="btn btn-ghost btn-sm" @click="nextMonth" aria-label="Następny miesiąc">›</button>
        </div>
      </div>

      <div v-if="rangeMode === 'custom' && customRangeEditing" class="custom-range card">
        <div class="custom-range-field">
          <label for="budget-range-from">Od</label>
          <input id="budget-range-from" v-model="customFrom" type="date" class="input-field" />
        </div>
        <div class="custom-range-field">
          <label for="budget-range-to">Do</label>
          <input id="budget-range-to" v-model="customTo" type="date" class="input-field" />
        </div>
        <button class="btn btn-accent btn-sm" :disabled="!customFrom || !customTo" @click="applyCustomRange">
          Pokaż
        </button>
      </div>

      <div v-else-if="rangeMode === 'custom'" class="custom-range-summary">
        <span>{{ formatDate(customFrom) }} - {{ formatDate(customTo) }}</span>
        <button class="btn btn-ghost btn-sm" @click="editCustomRange" aria-label="Edytuj zakres dat">Edytuj</button>
      </div>

      <div v-if="budgetStore.dueSoon.length" class="due-soon-list">
        <div v-for="r in budgetStore.dueSoon" :key="r.id" class="due-soon-banner card">
          <span>
            Nadchodzi: <strong>{{ r.description || r.categoryName }}</strong>,
            {{ formatAmount(r.amount, r.currency) }} ({{ formatDate(r.nextDueDate) }})
          </span>
          <button class="btn btn-accent btn-sm" @click="openAddFormFromRecurring(r)">Dodaj</button>
        </div>
      </div>

      <div v-if="budgetStore.stats" class="stats-row">
        <div class="stat-card card">
          <span class="stat-label">Przychody</span>
          <span class="stat-value income">+{{ formatAmount(budgetStore.stats.totalIncome, 'PLN') }}</span>
        </div>
        <div class="stat-card card">
          <span class="stat-label">Wydatki</span>
          <span class="stat-value expense">-{{ formatAmount(budgetStore.stats.totalExpense, 'PLN') }}</span>
        </div>
        <div class="stat-card card">
          <span class="stat-label">Bilans</span>
          <span class="stat-value" :class="budgetStore.stats.balance >= 0 ? 'income' : 'expense'">
            {{ formatAmount(budgetStore.stats.balance, 'PLN') }}
          </span>
        </div>
      </div>

      <div v-if="categoryBreakdown.length" class="card category-summary">
        <h3 class="category-summary-title">Wydatki wg kategorii</h3>
        <div v-for="c in categoryBreakdown" :key="c.categoryId" class="category-row">
          <div class="category-row-header">
            <ToolbarIcon v-if="hasIcon(c.icon)" :name="c.icon" :size="16" :style="{ color: c.color }" />
            <span v-else class="category-dot" :style="{ backgroundColor: c.color }"></span>
            <span class="category-name">{{ c.name }}</span>
            <span class="category-amount">{{ formatAmount(c.expense, 'PLN') }}</span>
            <span class="category-percent">{{ c.percent.toFixed(0) }}%</span>
          </div>
          <div class="category-bar-track">
            <div class="category-bar-fill" :style="{ width: c.percent + '%', backgroundColor: c.color }"></div>
          </div>
        </div>
      </div>

      <div v-if="showAddForm" class="add-form card">
        <p v-if="pendingRecurringId" class="recurring-hint">Zatwierdzasz cykliczny wpis - możesz poprawić dane przed dodaniem.</p>
        <div class="form-row">
          <select v-model="form.type" class="input-field">
            <option value="Expense">Wydatek</option>
            <option value="Income">Przychód</option>
          </select>

          <input
            v-model="form.categoryName"
            type="text"
            list="budget-category-options"
            class="input-field"
            placeholder="Kategoria (wybierz lub wpisz nową)…"
            maxlength="50"
          />
        </div>

        <div class="form-row">
          <input v-model="form.amount" type="number" min="0.01" step="0.01" class="input-field" placeholder="Kwota" />
          <input v-model="form.date" type="date" class="input-field" />
        </div>

        <div class="form-row">
          <input v-model="form.description" type="text" class="input-field" placeholder="Opis (opcjonalnie)" maxlength="500" />
        </div>

        <p v-if="formError" class="state-msg error-msg">{{ formError }}</p>

        <button class="btn btn-accent" :disabled="submitting" @click="handleSubmit">
          {{ submitting ? 'Dodawanie…' : 'Dodaj' }}
        </button>
      </div>

      <div class="list-tabs">
        <button class="list-tab-btn" :class="{ active: listMode === 'entries' }" @click="listMode = 'entries'">Wpisy</button>
        <button class="list-tab-btn" :class="{ active: listMode === 'recurring' }" @click="listMode = 'recurring'">Cykliczne</button>
        <button class="list-tab-btn" :class="{ active: listMode === 'categories' }" @click="listMode = 'categories'">Kategorie</button>
        <button
          v-if="listMode === 'recurring'"
          class="btn btn-ghost btn-sm list-tabs-action"
          @click="showRecurringForm ? closeRecurringForm() : (showRecurringForm = true)"
        >
          {{ showRecurringForm ? 'Anuluj' : '+ Dodaj cykliczny' }}
        </button>
      </div>

      <template v-if="listMode === 'entries'">
        <div v-if="budgetStore.categories.length" class="category-filter">
          <label for="budget-category-filter">Kategoria:</label>
          <select id="budget-category-filter" v-model="filterCategoryId" class="input-field">
            <option value="">Wszystkie</option>
            <option v-for="c in budgetStore.categories" :key="c.id" :value="c.id">{{ c.name }}</option>
          </select>
          <span v-if="filterCategoryId" class="filter-summary">
            {{ filteredEntries.length }} wpisów, bilans:
            <strong :class="filteredBalance >= 0 ? 'income' : 'expense'">{{ formatAmount(filteredBalance, 'PLN') }}</strong>
          </span>
        </div>

        <div v-if="budgetStore.loading" class="state-msg">Ładowanie…</div>
        <div v-else-if="budgetStore.error" class="state-msg error-msg">{{ budgetStore.error }}</div>
        <div v-else-if="!budgetStore.entries.length" class="empty-state card">
          <p>Brak wpisów. Dodaj pierwszy przychód lub wydatek.</p>
        </div>
        <div v-else-if="!filteredEntries.length" class="empty-state card">
          <p>Brak wpisów w tej kategorii.</p>
        </div>
        <ul v-else class="entries-list">
          <li v-for="entry in filteredEntries" :key="entry.id" class="entry-row card">
            <div class="entry-main">
              <span class="entry-category">{{ entry.categoryName }}</span>
              <span v-if="entry.description" class="entry-desc">{{ entry.description }}</span>
              <span v-if="groupId" class="entry-author">dodane przez: {{ entry.createdByUsername }}</span>
            </div>
            <div class="entry-side">
              <span class="entry-date">{{ formatDate(entry.date) }}</span>
              <span class="entry-amount" :class="entry.type === 'Income' ? 'income' : 'expense'">
                {{ entry.type === 'Income' ? '+' : '-' }}{{ formatAmount(entry.amount, entry.currency) }}
              </span>
              <button class="btn btn-ghost btn-sm" @click="handleDelete(entry.id)">Usuń</button>
            </div>
          </li>
        </ul>
      </template>

      <template v-else-if="listMode === 'recurring'">
        <div v-if="showRecurringForm" class="add-form card">
          <p v-if="editingRecurringId" class="recurring-hint">Edytujesz cykliczny wpis.</p>
          <div class="form-row">
            <select v-model="recurringForm.type" class="input-field">
              <option value="Expense">Wydatek</option>
              <option value="Income">Przychód</option>
            </select>
            <input
              v-model="recurringForm.categoryName"
              type="text"
              list="budget-category-options"
              class="input-field"
              placeholder="Kategoria (wybierz lub wpisz nową)…"
              maxlength="50"
            />
            <select v-model="recurringForm.frequency" class="input-field">
              <option value="Monthly">Co miesiąc</option>
              <option value="Weekly">Co tydzień</option>
            </select>
          </div>
          <div class="form-row">
            <input v-model="recurringForm.amount" type="number" min="0.01" step="0.01" class="input-field" placeholder="Kwota" />
            <input v-model="recurringForm.nextDueDate" type="date" class="input-field" />
          </div>
          <div class="form-row">
            <input v-model="recurringForm.description" type="text" class="input-field" placeholder="Opis (np. Wypłata, Czynsz)" maxlength="500" />
          </div>
          <div class="form-row">
            <button class="btn btn-accent" :disabled="recurringSubmitting" @click="handleCreateRecurring">
              {{ recurringSubmitting ? 'Zapisywanie…' : editingRecurringId ? 'Zapisz zmiany' : 'Dodaj cykliczny wpis' }}
            </button>
          </div>
        </div>

        <p v-if="!budgetStore.recurring.length" class="state-msg">Brak cyklicznych wpisów.</p>
        <ul v-else class="entries-list">
          <li v-for="r in budgetStore.recurring" :key="r.id" class="entry-row card">
            <div class="entry-main">
              <span class="entry-category">{{ r.categoryName }}</span>
              <span v-if="r.description" class="entry-desc">{{ r.description }}</span>
              <span class="entry-desc">
                {{ r.frequency === 'Monthly' ? 'Co miesiąc' : 'Co tydzień' }}, najbliższy: {{ formatDate(r.nextDueDate) }}
              </span>
            </div>
            <div class="entry-side">
              <span class="entry-amount" :class="r.type === 'Income' ? 'income' : 'expense'">
                {{ r.type === 'Income' ? '+' : '-' }}{{ formatAmount(r.amount, r.currency) }}
              </span>
              <button class="btn btn-ghost btn-sm" @click="openEditRecurringForm(r)">Edytuj</button>
              <button class="btn btn-ghost btn-sm" @click="handleDeleteRecurring(r.id)">Usuń</button>
            </div>
          </li>
        </ul>
      </template>

      <template v-else>
        <p v-if="categoryActionError" class="state-msg error-msg">{{ categoryActionError }}</p>
        <p v-if="!budgetStore.categories.length" class="state-msg">
          Brak kategorii. Pojawią się tu automatycznie po dodaniu pierwszego wpisu.
        </p>
        <ul v-else class="entries-list">
          <li v-for="c in budgetStore.categories" :key="c.id" class="entry-row card">
            <template v-if="editingCategoryId === c.id">
              <div class="category-edit-form">
                <div class="form-row category-edit-row">
                  <input v-model="categoryEditForm.name" type="text" class="input-field" placeholder="Nazwa" maxlength="50" />
                  <span class="input-field category-color-swatch">
                    <input v-model="categoryEditDisplayColor" type="color" />
                  </span>
                  <button
                    type="button"
                    class="btn btn-ghost btn-sm"
                    :disabled="!categoryEditForm.color"
                    title="Wróć do koloru liczonego automatycznie z ID kategorii"
                    @click="setCategoryColorAuto"
                  >
                    Automatyczny
                  </button>
                </div>
                <div class="icon-picker">
                  <button
                    type="button"
                    class="icon-picker-btn"
                    :class="{ active: !hasIcon(categoryEditForm.icon) }"
                    title="Brak ikony (kolor)"
                    @click="categoryEditForm.icon = NO_ICON"
                  >
                    <span class="category-dot" :style="{ backgroundColor: categoryEditDisplayColor }"></span>
                  </button>
                  <button
                    v-for="icon in CATEGORY_ICONS"
                    :key="icon"
                    type="button"
                    class="icon-picker-btn"
                    :class="{ active: categoryEditForm.icon === icon }"
                    @click="categoryEditForm.icon = icon"
                  >
                    <ToolbarIcon :name="icon" :size="16" :style="{ color: categoryEditDisplayColor }" />
                  </button>
                </div>
              </div>
              <div class="entry-side">
                <button class="btn btn-accent btn-sm" :disabled="categorySubmitting === c.id" @click="handleUpdateCategory">
                  Zapisz
                </button>
                <button class="btn btn-ghost btn-sm" @click="closeEditCategoryForm">Anuluj</button>
              </div>
            </template>
            <template v-else>
              <div class="entry-main category-entry-main">
                <ToolbarIcon v-if="hasIcon(c.icon)" :name="c.icon" :size="16" :style="{ color: resolveCategoryColor(c) }" />
                <span v-else class="category-dot" :style="{ backgroundColor: resolveCategoryColor(c) }"></span>
                <span class="entry-category">{{ c.name }}</span>
              </div>
              <div class="entry-side">
                <button class="btn btn-ghost btn-sm" @click="openEditCategoryForm(c)">Edytuj</button>
                <button class="btn btn-ghost btn-sm" :disabled="categorySubmitting === c.id" @click="handleDeleteCategory(c.id)">
                  Usuń
                </button>
              </div>
            </template>
          </li>
        </ul>
      </template>
    </div>
  </AppLayout>
</template>

<style scoped>
.budget-page {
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

.page-header-actions {
  display: flex;
  gap: 0.75rem;
  flex-wrap: wrap;
}

.scan-result h3 {
  font-size: 1rem;
  color: var(--color-primary);
  margin: 0;
}

.scan-items-list {
  list-style: none;
  display: flex;
  flex-direction: column;
  gap: 0.5rem;
  padding: 0;
  margin: 0;
}

.scan-row-items {
  margin: 0.25rem 0 0 1.75rem;
  font-size: 0.85rem;
  opacity: 0.7;
  overflow-wrap: anywhere;
}

.scan-badge {
  display: inline-block;
  margin-right: 0.5rem;
  padding: 0 0.5rem;
  border-radius: 999px;
  border: 1px solid currentColor;
  font-size: 0.75rem;
  color: var(--color-primary);
}

.scan-item-row {
  display: flex;
  align-items: center;
  gap: 0.75rem;
}

.scan-item-row .input-field {
  flex: 1;
}

.scan-amount {
  max-width: 120px;
  flex: 0 0 auto !important;
}

.category-filter {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 0.75rem;
}

.category-filter .input-field {
  flex: 0 1 220px;
  min-width: 0;
}

.filter-summary {
  font-size: 0.9rem;
}

.range-bar {
  display: flex;
  align-items: center;
  gap: 1rem;
  flex-wrap: wrap;
}

.range-switch {
  display: inline-flex;
  padding: 0.25rem;
  gap: 0.25rem;
  background: var(--color-surface-muted, rgba(0, 0, 0, 0.04));
  border-radius: 0.625rem;
}

.range-switch-btn {
  border: none;
  background: transparent;
  padding: 0.375rem 0.875rem;
  border-radius: 0.5rem;
  font-size: 0.8125rem;
  font-weight: 500;
  color: var(--color-text-muted);
  cursor: pointer;
  transition: background-color 0.15s, color 0.15s;
}

.range-switch-btn:hover {
  color: var(--color-text);
}

.range-switch-btn.active {
  background: var(--color-surface, #fff);
  color: var(--color-primary);
  box-shadow: 0 1px 2px rgba(0, 0, 0, 0.08);
}

.month-nav {
  display: flex;
  align-items: center;
  gap: 0.5rem;
}

.month-label {
  font-weight: 600;
  min-width: 160px;
  text-align: center;
}

.custom-range {
  display: flex;
  align-items: flex-end;
  gap: 0.75rem;
  flex-wrap: wrap;
  padding: 1rem 1.25rem;
}

.custom-range-field {
  display: flex;
  flex-direction: column;
  gap: 0.25rem;
}

.custom-range-field label {
  font-size: 0.75rem;
  color: var(--color-text-muted);
}

.custom-range-summary {
  display: flex;
  align-items: center;
  gap: 0.75rem;
  font-size: 0.875rem;
  color: var(--color-text-muted);
}

.list-tabs {
  display: flex;
  align-items: center;
  gap: 1.5rem;
  border-bottom: 1px solid var(--color-border, rgba(0, 0, 0, 0.08));
  margin-top: 0.5rem;
}

.list-tab-btn {
  border: none;
  background: transparent;
  padding: 0.625rem 0.125rem;
  margin-bottom: -1px;
  border-bottom: 2px solid transparent;
  font-size: 0.9375rem;
  font-weight: 500;
  color: var(--color-text-muted);
  cursor: pointer;
}

.list-tab-btn:hover {
  color: var(--color-text);
}

.list-tab-btn.active {
  color: var(--color-primary);
  border-bottom-color: var(--color-primary);
}

.list-tabs-action {
  margin-left: auto;
}

.due-soon-list {
  display: flex;
  flex-direction: column;
  gap: 0.5rem;
}

.due-soon-banner {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 1rem;
  padding: 0.75rem 1.125rem;
  border-left: 3px solid var(--color-accent, #79c7c5);
  flex-wrap: wrap;
}

.recurring-hint {
  font-size: 0.8125rem;
  color: var(--color-text-muted);
  margin: 0;
}

.stats-row {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(160px, 1fr));
  gap: 1rem;
}

.stat-card {
  display: flex;
  flex-direction: column;
  gap: 0.25rem;
  padding: 1rem 1.25rem;
}

.stat-label {
  font-size: 0.8125rem;
  color: var(--color-text-muted);
}

.stat-value {
  font-size: 1.375rem;
  font-weight: 700;
}

.income {
  color: var(--muted-teal, #3a8a6f);
}

.expense {
  color: #c0554a;
}

.category-summary {
  display: flex;
  flex-direction: column;
  gap: 0.875rem;
  padding: 1.25rem;
}

.category-summary-title {
  font-size: 1rem;
  font-weight: 600;
  color: var(--color-primary);
  margin: 0;
}

.category-row {
  display: flex;
  flex-direction: column;
  gap: 0.375rem;
}

.category-row-header {
  display: flex;
  align-items: center;
  gap: 0.5rem;
  font-size: 0.875rem;
}

.category-dot {
  width: 0.625rem;
  height: 0.625rem;
  border-radius: 50%;
  flex-shrink: 0;
}

.category-name {
  flex: 1;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.category-amount {
  color: var(--color-text-muted);
}

.category-percent {
  font-weight: 600;
  min-width: 2.5rem;
  text-align: right;
}

.category-bar-track {
  height: 0.375rem;
  border-radius: 999px;
  background: var(--color-border, rgba(0, 0, 0, 0.08));
  overflow: hidden;
}

.category-bar-fill {
  height: 100%;
  border-radius: 999px;
}

.add-form {
  display: flex;
  flex-direction: column;
  gap: 0.75rem;
  padding: 1.25rem;
}

.form-row {
  display: flex;
  gap: 0.75rem;
  flex-wrap: wrap;
}

.form-row .input-field {
  flex: 1;
  min-width: 140px;
}

.entries-list {
  list-style: none;
  display: flex;
  flex-direction: column;
  gap: 0.5rem;
  padding: 0;
  margin: 0;
}

.entry-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 1rem;
  padding: 0.875rem 1.125rem;
  flex-wrap: wrap;
}

.entry-main {
  display: flex;
  flex-direction: column;
  gap: 0.15rem;
  min-width: 0;
}

.entry-category {
  font-weight: 600;
}

.entry-desc,
.entry-author {
  font-size: 0.8125rem;
  color: var(--color-text-muted);
}

.entry-side {
  display: flex;
  align-items: center;
  gap: 0.875rem;
}

.entry-date {
  font-size: 0.8125rem;
  color: var(--color-text-muted);
}

.entry-amount {
  font-weight: 700;
  min-width: 90px;
  text-align: right;
}

.category-edit-form {
  display: flex;
  flex-direction: column;
  gap: 0.625rem;
  flex: 1;
}

.category-edit-row {
  flex: 1;
}

.category-color-swatch {
  flex: 0 0 48px;
  min-width: 48px;
  padding: 0.25rem;
  box-sizing: border-box;
  display: flex;
}

.category-color-swatch input[type='color'] {
  width: 100%;
  height: 100%;
  padding: 0;
  border: 0;
  background: none;
  cursor: pointer;
}

.icon-picker {
  display: flex;
  flex-wrap: wrap;
  gap: 0.375rem;
}

.icon-picker-btn {
  display: flex;
  align-items: center;
  justify-content: center;
  width: 2rem;
  height: 2rem;
  border-radius: 0.5rem;
  border: 1px solid var(--color-border, rgba(0, 0, 0, 0.08));
  background: transparent;
  cursor: pointer;
}

.icon-picker-btn.active {
  border-color: var(--color-primary);
  background: var(--color-surface-muted, rgba(0, 0, 0, 0.04));
}

.category-entry-main {
  flex-direction: row !important;
  align-items: center;
  gap: 0.5rem;
}

.empty-state {
  text-align: center;
  padding: 3rem 1.5rem;
  color: var(--color-text-muted);
}

.state-msg {
  text-align: center;
  padding: 1rem;
  color: var(--color-text-muted);
}

.error-msg {
  color: #c0554a;
}
</style>

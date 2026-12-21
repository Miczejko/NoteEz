<script setup>
defineProps({
  name: { type: String, required: true },
  size: { type: Number, default: 16 },
})
</script>

<template>
  <svg
    class="toolbar-icon"
    viewBox="0 0 20 20"
    :width="size"
    :height="size"
    fill="none"
    stroke="currentColor"
    stroke-width="1.6"
    stroke-linecap="round"
    stroke-linejoin="round"
  >
    <template v-if="name === 'bold'">
      <path d="M6 4h5a3 3 0 0 1 0 6H6zM6 10h5.5a3 3 0 0 1 0 6H6z" />
    </template>
    <template v-else-if="name === 'italic'">
      <path d="M9 4h6M5 16h6M12 4 8 16" />
    </template>
    <template v-else-if="name === 'strike'">
      <path d="M4 10h12M7 6c0-1 1.2-2 3-2s3.2 1 3 2.2M7 14c0 1 1.2 2 3 2s3.2-1 3-2.5" />
    </template>
    <template v-else-if="name === 'heading'">
      <path d="M5 4v12M13 4v12M5 10h8" />
    </template>
    <template v-else-if="name === 'bulletList'">
      <circle cx="4.5" cy="5" r="1" fill="currentColor" stroke="none" />
      <circle cx="4.5" cy="10" r="1" fill="currentColor" stroke="none" />
      <circle cx="4.5" cy="15" r="1" fill="currentColor" stroke="none" />
      <path d="M8 5h8M8 10h8M8 15h8" />
    </template>
    <template v-else-if="name === 'orderedList'">
      <path d="M8 5h8M8 10h8M8 15h8" />
      <path d="M4 4.5v3M3.3 4.5h1.4M3.3 7.5h1.4M4 10.2c1 0 1.5.4 1.5 1s-.5.8-1 .9c.6.1 1.1.4 1.1 1s-.6 1-1.5 1c-.5 0-.9-.1-1.2-.3" stroke-width="1.1" />
    </template>
    <template v-else-if="name === 'checkbox'">
      <rect x="4" y="4" width="12" height="12" rx="2.5" />
      <path d="M6.5 10.2 9 12.5l4.5-5.2" />
    </template>
    <template v-else-if="name === 'quote'">
      <path d="M5.5 6.5c-1.4 0-2.5 1.1-2.5 2.5S4.1 11.5 5.5 11.5c.2 1.6-.7 2.9-2 3.5M12.5 6.5c-1.4 0-2.5 1.1-2.5 2.5s1.1 2.5 2.5 2.5c.2 1.6-.7 2.9-2 3.5" />
    </template>
    <template v-else-if="name === 'code'">
      <path d="M7 5 3 10l4 5M13 5l4 5-4 5M11 4 9 16" />
    </template>
    <template v-else-if="name === 'drawing'">
      <path d="M4 16 4.7 13 13 4.7a1.5 1.5 0 0 1 2.1 2.1L7 15z" />
      <path d="M11.2 6.5 13.5 8.8" />
    </template>
    <template v-else-if="name === 'eraser'">
      <rect x="5.2" y="8" width="10" height="6" rx="1.3" transform="rotate(-25 10 11)" />
      <path d="M4.5 15.5h11" />
    </template>
    <template v-else-if="name === 'fullscreen'">
      <path d="M4 8V4h4M16 8V4h-4M4 12v4h4M16 12v4h-4" />
    </template>
    <template v-else-if="name === 'mic'">
      <rect x="8" y="3" width="4" height="8" rx="2" />
      <path d="M5 9a5 5 0 0 0 10 0M10 14v3M7.5 17h5" />
    </template>
    <template v-else-if="name === 'device'">
      <rect x="4" y="3" width="12" height="14" rx="1.5" />
      <path d="M8.3 15h3.4" />
    </template>
    <template v-else-if="name === 'trash'">
      <path d="M4 6h12M8 6V4.5A1.5 1.5 0 0 1 9.5 3h1A1.5 1.5 0 0 1 12 4.5V6M6 6l.7 9.5A1.5 1.5 0 0 0 8.2 17h3.6a1.5 1.5 0 0 0 1.5-1.5L14 6" />
    </template>
    <template v-else-if="name === 'clipboard'">
      <rect x="5" y="4" width="10" height="13" rx="1.5" />
      <path d="M8 4V3.5A1.5 1.5 0 0 1 9.5 2h1A1.5 1.5 0 0 1 12 3.5V4" />
      <path d="M7.5 9h5M7.5 12h5" />
    </template>
    <template v-else-if="name === 'gear'">
      <g>
        <rect
          v-for="angle in [0, 45, 90, 135, 180, 225, 270, 315]"
          :key="angle"
          x="8.85"
          y="2.4"
          width="2.3"
          height="2.6"
          rx="0.5"
          fill="currentColor"
          stroke="none"
          :transform="`rotate(${angle} 10 10)`"
        />
        <circle cx="10" cy="10" r="6.1" />
        <circle cx="10" cy="10" r="2.3" />
      </g>
    </template>
    <template v-else-if="name === 'arrow-left'">
      <path d="M12.5 4.5 6 10l6.5 5.5" />
    </template>
    <template v-else-if="name === 'calendar'">
      <rect x="3.5" y="4.5" width="13" height="12" rx="1.8" />
      <path d="M3.5 8.3h13M7 3v2.6M13 3v2.6" />
    </template>
    <template v-else-if="name === 'chevron-down'">
      <path d="M5 8l5 5 5-5" />
    </template>
    <template v-else-if="name === 'thermometer'">
      <path d="M8.5 11.6V4.5a1.5 1.5 0 0 1 3 0v7.1a3 3 0 1 1-3 0Z" />
      <path d="M10 8v5.2" />
    </template>
    <template v-else-if="name === 'chevron-left'">
      <path d="M12 5 7 10l5 5" />
    </template>
    <template v-else-if="name === 'chevron-right'">
      <path d="M8 5l5 5-5 5" />
    </template>
    <template v-else-if="name === 'grid'">
      <rect x="3.5" y="3.5" width="5.5" height="5.5" rx="1" />
      <rect x="11" y="3.5" width="5.5" height="5.5" rx="1" />
      <rect x="3.5" y="11" width="5.5" height="5.5" rx="1" />
      <rect x="11" y="11" width="5.5" height="5.5" rx="1" />
    </template>
    <template v-else-if="name === 'list'">
      <path d="M4 5.5h12M4 10h12M4 14.5h12" />
    </template>
    <template v-else-if="name === 'plus'">
      <path d="M10 4v12M4 10h12" />
    </template>
    <template v-else-if="name === 'close'">
      <path d="M5 5l10 10M15 5 5 15" />
    </template>
    <template v-else-if="name === 'users'">
      <circle cx="7" cy="7" r="2.6" />
      <path d="M2.5 16c0-2.7 2-4.5 4.5-4.5s4.5 1.8 4.5 4.5" />
      <circle cx="14" cy="7.5" r="2.1" />
      <path d="M12.8 11.7c1.9.3 3.2 1.7 3.2 4" />
    </template>
    <template v-else-if="name === 'wallet'">
      <rect x="3" y="5.5" width="14" height="10" rx="2" />
      <path d="M3 8.5h14" />
      <circle cx="13.5" cy="11.5" r="1" fill="currentColor" stroke="none" />
    </template>
    <template v-else-if="name === 'bell'">
      <path d="M6 8a4 4 0 0 1 8 0c0 3.5 1.2 4.5 1.2 4.5H4.8S6 11.5 6 8Z" />
      <path d="M8.5 15a1.5 1.5 0 0 0 3 0" />
    </template>
    <template v-else-if="name === 'shopping-cart'">
      <path d="M3 4h2l1.6 9.5a2 2 0 0 0 2 1.7h6a2 2 0 0 0 2-1.6L18 7H6" />
      <circle cx="8.5" cy="17" r="1.3" fill="currentColor" stroke="none" />
      <circle cx="14.5" cy="17" r="1.3" fill="currentColor" stroke="none" />
    </template>
    <template v-else-if="name === 'home'">
      <path d="M4 10 10 4l6 6" />
      <path d="M5.5 8.5V16h9V8.5" />
    </template>
    <template v-else-if="name === 'car'">
      <path d="M4 13 5 8.5a1.6 1.6 0 0 1 1.5-1h7a1.6 1.6 0 0 1 1.5 1L16 13" />
      <rect x="3" y="13" width="14" height="3.5" rx="1" />
      <circle cx="6.5" cy="16.5" r="1.3" fill="currentColor" stroke="none" />
      <circle cx="13.5" cy="16.5" r="1.3" fill="currentColor" stroke="none" />
    </template>
    <template v-else-if="name === 'food'">
      <path d="M6 3v6a1.5 1.5 0 0 0 3 0V3M7.5 9v8" />
      <path d="M13 3c-1 .3-1.5 1.5-1.5 3s.5 2.7 1.5 3v8" />
    </template>
    <template v-else-if="name === 'heart'">
      <path d="M10 16.5 4.3 11a3.5 3.5 0 0 1 5-5l.7.8.7-.8a3.5 3.5 0 0 1 5 5Z" />
    </template>
    <template v-else-if="name === 'gift'">
      <rect x="4" y="8.5" width="12" height="8" rx="1" />
      <path d="M4 8.5h12M10 8.5v8" />
      <path d="M10 8.5c-2 0-3.5-1.5-3-3s2.5-1.5 3 .5c.5-2 2.5-1.5 3-.5s-1 3-3 3Z" />
    </template>
    <template v-else-if="name === 'plane'">
      <path d="M17 3 3 9.5l5.5 2L12 17l1.5-5.5L17 3Z" />
      <path d="M8.5 11.5 12 8" />
    </template>
    <template v-else-if="name === 'book'">
      <path d="M10 5c-1.5-1-4-1.3-6-.7v10.4c2-.6 4.5-.3 6 .7 1.5-1 4-1.3 6-.7V4.3c-2-.6-4.5-.3-6 .7Z" />
      <path d="M10 5v10.7" />
    </template>
    <template v-else-if="name === 'paw'">
      <circle cx="6.5" cy="7.5" r="1.3" fill="currentColor" stroke="none" />
      <circle cx="9.5" cy="5.5" r="1.3" fill="currentColor" stroke="none" />
      <circle cx="13" cy="5.8" r="1.3" fill="currentColor" stroke="none" />
      <circle cx="15" cy="8.5" r="1.3" fill="currentColor" stroke="none" />
      <path d="M10.5 10c-3 0-5 2-5 4.2 0 1.6 1.4 2.3 2.8 1.6 1-.5 1.9-.5 2.2-.5.3 0 1.2 0 2.2.5 1.4.7 2.8 0 2.8-1.6 0-2.2-2-4.2-5-4.2Z" />
    </template>
    <template v-else-if="name === 'briefcase'">
      <rect x="3.5" y="7" width="13" height="9" rx="1.5" />
      <path d="M7.5 7V5.5A1.5 1.5 0 0 1 9 4h2a1.5 1.5 0 0 1 1.5 1.5V7" />
      <path d="M3.5 11h13" />
    </template>
    <template v-else-if="name === 'piggy-bank'">
      <path d="M5 10c0-2.8 2.5-5 5.5-5 2.3 0 4.2 1.3 5 3.2l1.5-.3-.3 2-1 .5c0 2.8-2.5 5-5.2 5-.6 0-1.1-.1-1.6-.3L7.5 17l-1.3-1.3.7-1.3C5.7 13.5 5 11.9 5 10Z" />
      <circle cx="13" cy="9" r="0.8" fill="currentColor" stroke="none" />
    </template>
    <template v-else-if="name === 'repeat'">
      <path d="M5 8a5 5 0 0 1 8.5-3.5M15 12a5 5 0 0 1-8.5 3.5" />
      <path d="M13 2.5V5h2.5M7 17.5V15H4.5" />
    </template>
    <template v-else-if="name === 'phone'">
      <rect x="6.5" y="3" width="7" height="14" rx="1.5" />
      <path d="M9 14.5h2" />
    </template>
    <template v-else-if="name === 'bolt'">
      <path d="M11 3 5 11h4l-1 6 6-9h-4Z" />
    </template>
  </svg>
</template>

<style scoped>
.toolbar-icon {
  display: block;
}
</style>

using Microsoft.EntityFrameworkCore;
using NoteEz_Server.Data;
using NoteEz_Server.Models;

namespace NoteEz_Server.Services
{
    public class ClimateReadingService
    {
        public const int MaxReadingsPerRequest = 100;
        public const int MaxAgeSeconds = 7 * 24 * 3600;   // starsze pomiary z bufora urzadzenia odrzucamy
        public const int RetentionDays = 14;             // pomiary starsze niz to sa usuwane przy zapisie (= MaxHistoryDays)
        public const int MaxHistoryDays = 14;             // maksymalny zakres jednego zapytania o historie

        private readonly AppDbContext _db;
        public ClimateReadingService(AppDbContext db) => _db = db;

        // Zwraca komunikat bledu walidacji albo null, gdy paczka jest poprawna.
        public static string? Validate(PostClimateReadingsRequest? request)
        {
            if (request?.Readings is null || request.Readings.Count == 0)
                return "Brak pomiarów (readings).";
            if (request.Readings.Count > MaxReadingsPerRequest)
                return $"Maksymalnie {MaxReadingsPerRequest} pomiarów w jednym żądaniu.";

            for (var i = 0; i < request.Readings.Count; i++)
            {
                var r = request.Readings[i];
                if (r is null) return $"Pomiar {i}: pusty.";
                if (r.AgeSeconds is null || r.AgeSeconds < 0 || r.AgeSeconds > MaxAgeSeconds)
                    return $"Pomiar {i}: ageSeconds musi być w zakresie 0..{MaxAgeSeconds}.";
                // zakres pomiarowy SHT40
                if (r.TemperatureC is null || float.IsNaN(r.TemperatureC.Value) || r.TemperatureC < -40 || r.TemperatureC > 125)
                    return $"Pomiar {i}: temperatureC poza zakresem -40..125.";
                if (r.HumidityPct is null || float.IsNaN(r.HumidityPct.Value) || r.HumidityPct < 0 || r.HumidityPct > 100)
                    return $"Pomiar {i}: humidityPct poza zakresem 0..100.";
                if (r.BatteryVoltage is not null && (float.IsNaN(r.BatteryVoltage.Value) || r.BatteryVoltage < 0 || r.BatteryVoltage > 10))
                    return $"Pomiar {i}: batteryVoltage poza zakresem 0..10.";
                if (r.BatteryPercent is not null && (r.BatteryPercent < 0 || r.BatteryPercent > 100))
                    return $"Pomiar {i}: batteryPercent poza zakresem 0..100.";
            }
            return null;
        }

        public async Task<int> AddReadingsAsync(Guid deviceId, PostClimateReadingsRequest request)
        {
            var now = DateTime.UtcNow;
            foreach (var r in request.Readings!)
            {
                _db.ClimateReadings.Add(new ClimateReading
                {
                    DeviceId = deviceId,
                    MeasuredAt = now.AddSeconds(-r.AgeSeconds!.Value),
                    ReceivedAt = now,
                    TemperatureC = r.TemperatureC!.Value,
                    HumidityPct = r.HumidityPct!.Value,
                    BatteryVoltage = r.BatteryVoltage,
                    BatteryPercent = r.BatteryPercent,
                });
            }

            // Retencja: przy okazji zapisu usuwamy stare pomiary tego urzadzenia. Zwykle to 0-kilka
            // wierszy (indeks DeviceId+MeasuredAt), wiec nie potrzeba osobnego zadania w tle.
            var cutoff = now.AddDays(-RetentionDays);
            var old = await _db.ClimateReadings
                .Where(c => c.DeviceId == deviceId && c.MeasuredAt < cutoff)
                .ToListAsync();
            _db.ClimateReadings.RemoveRange(old);

            await _db.SaveChangesAsync();
            return request.Readings!.Count;
        }

        private Task<bool> OwnsDeviceAsync(Guid userId, Guid deviceId) =>
            _db.Devices.AnyAsync(d => d.Id == deviceId && d.UserId == userId);

        // null = urzadzenie nie istnieje albo nie nalezy do uzytkownika
        public async Task<(bool Found, ClimateReadingDto? Latest)> GetLatestAsync(Guid userId, Guid deviceId)
        {
            if (!await OwnsDeviceAsync(userId, deviceId)) return (false, null);

            var latest = await _db.ClimateReadings
                .Where(c => c.DeviceId == deviceId)
                .OrderByDescending(c => c.MeasuredAt)
                .Select(c => new ClimateReadingDto(c.MeasuredAt, c.TemperatureC, c.HumidityPct, c.BatteryVoltage, c.BatteryPercent))
                .FirstOrDefaultAsync();
            return (true, latest);
        }

        public async Task<List<ClimateReadingDto>?> GetHistoryAsync(Guid userId, Guid deviceId, DateTime from, DateTime to)
        {
            if (!await OwnsDeviceAsync(userId, deviceId)) return null;

            return await _db.ClimateReadings
                .Where(c => c.DeviceId == deviceId && c.MeasuredAt >= from && c.MeasuredAt <= to)
                .OrderBy(c => c.MeasuredAt)
                .Select(c => new ClimateReadingDto(c.MeasuredAt, c.TemperatureC, c.HumidityPct, c.BatteryVoltage, c.BatteryPercent))
                .ToListAsync();
        }
    }
}

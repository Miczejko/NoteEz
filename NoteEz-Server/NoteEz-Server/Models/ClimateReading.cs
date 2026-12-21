using System.ComponentModel.DataAnnotations;

namespace NoteEz_Server.Models
{
    // Pomiar temperatury/wilgotnosci z czujnika SHT40 urzadzenia ESP32 (+ stan baterii w chwili pomiaru).
    public class ClimateReading
    {
        [Key]
        public long Id { get; set; }
        public Guid DeviceId { get; set; }
        public Device Device { get; set; } = null!;

        // Czas pomiaru (UTC) liczony przez serwer: ReceivedAt - AgeSeconds z requestu.
        // ESP32 po deep sleepie nie zna aktualnej godziny, wiec wysyla tylko "ile sekund temu".
        public DateTime MeasuredAt { get; set; }
        public DateTime ReceivedAt { get; set; }

        public float TemperatureC { get; set; }
        public float HumidityPct { get; set; }
        public float? BatteryVoltage { get; set; }
        public int? BatteryPercent { get; set; }
    }

    // Jeden pomiar w paczce wysylanej przez urzadzenie. Pola nullable, zeby brak pola
    // dalo sie odrzucic jawnym 400 (a nie cicho potraktowac jako 0).
    public record ClimateReadingInput(int? AgeSeconds, float? TemperatureC, float? HumidityPct, float? BatteryVoltage, int? BatteryPercent);

    public record PostClimateReadingsRequest(List<ClimateReadingInput>? Readings);

    public record ClimateReadingDto(DateTime MeasuredAt, float TemperatureC, float HumidityPct, float? BatteryVoltage, int? BatteryPercent);
}

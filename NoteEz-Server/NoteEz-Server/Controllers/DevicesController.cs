using Microsoft.AspNetCore.Authorization;
using Microsoft.AspNetCore.Mvc;
using NoteEz_Server.Models;
using NoteEz_Server.Services;
using System.Security.Claims;

namespace NoteEz_Server.Controllers
{
    // Api/Controllers/DevicesController.cs — zarządzanie z poziomu Vue (JWT)
    [ApiController]
    [Route("api/devices")]
    [Authorize] // JWT
    public class DevicesController : ControllerBase
    {
        private readonly DevicePairingService _pairing;
        private readonly ClimateReadingService _climate;

        public DevicesController(DevicePairingService pairing, ClimateReadingService climate)
        {
            _pairing = pairing;
            _climate = climate;
        }

        private Guid UserId => Guid.Parse(User.FindFirstValue(ClaimTypes.NameIdentifier)!);

        [HttpPost("pair-init")]
        public async Task<IActionResult> InitPairing() => Ok(await _pairing.InitPairingAsync(UserId));

        [HttpGet]
        public async Task<IActionResult> GetDevices() => Ok(await _pairing.GetUserDevicesAsync(UserId));

        [HttpDelete("{deviceId}")]
        public async Task<IActionResult> Revoke(Guid deviceId)
            => await _pairing.RevokeAsync(UserId, deviceId) ? NoContent() : NotFound();

        // Trwale usuwa ODWOLANE urzadzenie wraz z historia pomiarow (409 dla aktywnego).
        [HttpDelete("{deviceId}/permanent")]
        public async Task<IActionResult> DeletePermanently(Guid deviceId)
        {
            return await _pairing.DeleteRevokedAsync(UserId, deviceId) switch
            {
                DevicePairingService.DeleteDeviceResult.Deleted => NoContent(),
                DevicePairingService.DeleteDeviceResult.NotRevoked => Conflict(new { message = "Najpierw odwołaj urządzenie." }),
                _ => NotFound(),
            };
        }

        // Ostatni pomiar temperatury/wilgotnosci z urzadzenia; 204 gdy jeszcze nic nie wyslalo.
        [HttpGet("{deviceId}/climate/latest")]
        public async Task<IActionResult> GetLatestClimate(Guid deviceId)
        {
            var (found, latest) = await _climate.GetLatestAsync(UserId, deviceId);
            if (!found) return NotFound();
            return latest is null ? NoContent() : Ok(latest);
        }

        // Historia pomiarow w zakresie [from, to] (UTC). Domyslnie ostatnie 24 h,
        // maksymalnie ClimateReadingService.MaxHistoryDays dni na jedno zapytanie.
        [HttpGet("{deviceId}/climate")]
        public async Task<IActionResult> GetClimateHistory(Guid deviceId, [FromQuery] DateTime? from, [FromQuery] DateTime? to)
        {
            var toUtc = (to ?? DateTime.UtcNow).ToUniversalTime();
            var fromUtc = (from ?? toUtc.AddHours(-24)).ToUniversalTime();
            if (fromUtc > toUtc) return BadRequest(new { message = "Parametr from musi być wcześniejszy niż to." });
            if (toUtc - fromUtc > TimeSpan.FromDays(ClimateReadingService.MaxHistoryDays))
                return BadRequest(new { message = $"Maksymalny zakres to {ClimateReadingService.MaxHistoryDays} dni." });

            var history = await _climate.GetHistoryAsync(UserId, deviceId, fromUtc, toUtc);
            return history is null ? NotFound() : Ok(history);
        }
    }
}

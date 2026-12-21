using Microsoft.AspNetCore.Authorization;
using Microsoft.AspNetCore.Mvc;
using NoteEz_Server.Models;
using NoteEz_Server.Services;

namespace NoteEz_Server.Controllers
{
    // Odbior pomiarow temperatury/wilgotnosci z ESP32 (klucz X-Api-Key).
    // Urzadzenie budzi sie z deep sleepu, wysyla paczke zbuforowanych pomiarow i zasypia.
    [ApiController]
    [Route("api/device-climate")]
    [Authorize(AuthenticationSchemes = "DeviceApiKey")]
    public class DeviceClimateController : ControllerBase
    {
        private readonly ClimateReadingService _climate;
        public DeviceClimateController(ClimateReadingService climate) => _climate = climate;

        private Guid DeviceId => Guid.Parse(User.FindFirst("DeviceId")!.Value);

        [HttpPost("readings")]
        [RequestSizeLimit(32_000)]
        public async Task<IActionResult> PostReadings([FromBody] PostClimateReadingsRequest? request)
        {
            var error = ClimateReadingService.Validate(request);
            if (error is not null) return BadRequest(new { message = error });

            var saved = await _climate.AddReadingsAsync(DeviceId, request!);
            return Ok(new { saved });
        }
    }
}

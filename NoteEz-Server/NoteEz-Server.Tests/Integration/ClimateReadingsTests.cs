using System.Net;
using System.Net.Http.Headers;
using System.Net.Http.Json;
using System.Text.Json;
using Microsoft.AspNetCore.Mvc.Testing;
using Xunit;

namespace NoteEz_Server.Tests.Integration
{
    // POST /api/device-climate/readings (X-Api-Key) + odczyt przez wlasciciela
    // GET /api/devices/{id}/climate[/latest] (JWT), z prawdziwym przeplywem parowania.
    public class ClimateReadingsTests
    {
        private const string TestTurnstileToken = "test-turnstile-token";

        private static HttpClient CreateClient(CustomWebApplicationFactory factory) =>
            factory.CreateClient(new WebApplicationFactoryClientOptions { AllowAutoRedirect = false });

        private static async Task<string> RegisterAndLoginAsync(HttpClient client)
        {
            var username = $"u{Guid.NewGuid():N}"[..16];
            var email = $"{username}@test.local";
            await client.PostAsJsonAsync("/api/auth/register",
                new { username, email, password = "Password123!", turnstileToken = TestTurnstileToken, consentAccepted = true });

            var link = TestEmailCapture.VerificationLinks[email];
            var token = link[(link.IndexOf("token=", StringComparison.Ordinal) + "token=".Length)..];
            await client.GetAsync($"/api/auth/verify-email?token={token}");

            var login = await client.PostAsJsonAsync("/api/auth/login",
                new { username, password = "Password123!", turnstileToken = TestTurnstileToken, consentAccepted = true });
            login.EnsureSuccessStatusCode();
            return (await login.Content.ReadFromJsonAsync<JsonElement>()).GetProperty("accessToken").GetString()!;
        }

        // Paruje urzadzenie z kontem i zwraca (klucz API, id urzadzenia).
        private static async Task<(string ApiKey, Guid DeviceId)> PairDeviceAsync(HttpClient client, string jwt)
        {
            var init = new HttpRequestMessage(HttpMethod.Post, "/api/devices/pair-init");
            init.Headers.Authorization = new AuthenticationHeaderValue("Bearer", jwt);
            var initResponse = await client.SendAsync(init);
            initResponse.EnsureSuccessStatusCode();
            var code = (await initResponse.Content.ReadFromJsonAsync<JsonElement>()).GetProperty("code").GetString()!;

            var claim = await client.PostAsJsonAsync("/api/devices/claim", new { code, deviceName = "test-esp32" });
            claim.EnsureSuccessStatusCode();
            var apiKey = (await claim.Content.ReadFromJsonAsync<JsonElement>()).GetProperty("apiKey").GetString()!;

            var list = await GetAsync(client, jwt, "/api/devices");
            var devices = await list.Content.ReadFromJsonAsync<JsonElement>();
            return (apiKey, devices[0].GetProperty("id").GetGuid());
        }

        private static Task<HttpResponseMessage> PostReadingsAsync(HttpClient client, string? apiKey, object body)
        {
            var request = new HttpRequestMessage(HttpMethod.Post, "/api/device-climate/readings")
            {
                Content = JsonContent.Create(body)
            };
            if (apiKey is not null) request.Headers.Add("X-Api-Key", apiKey);
            return client.SendAsync(request);
        }

        private static Task<HttpResponseMessage> GetAsync(HttpClient client, string jwt, string url)
        {
            var request = new HttpRequestMessage(HttpMethod.Get, url);
            request.Headers.Authorization = new AuthenticationHeaderValue("Bearer", jwt);
            return client.SendAsync(request);
        }

        [Fact]
        public async Task PostReadings_ThenOwnerSeesLatestAndHistory()
        {
            using var factory = new CustomWebApplicationFactory();
            var client = CreateClient(factory);
            var jwt = await RegisterAndLoginAsync(client);
            var (apiKey, deviceId) = await PairDeviceAsync(client, jwt);

            var latestBefore = await GetAsync(client, jwt, $"/api/devices/{deviceId}/climate/latest");
            Assert.Equal(HttpStatusCode.NoContent, latestBefore.StatusCode);

            var post = await PostReadingsAsync(client, apiKey, new
            {
                readings = new object[]
                {
                    new { ageSeconds = 1200, temperatureC = 21.0, humidityPct = 40.0, batteryVoltage = 3.9, batteryPercent = 75 },
                    new { ageSeconds = 600, temperatureC = 21.5, humidityPct = 42.0 },
                    new { ageSeconds = 0, temperatureC = 22.4, humidityPct = 45.0, batteryVoltage = 3.88, batteryPercent = 73 },
                }
            });
            Assert.Equal(HttpStatusCode.OK, post.StatusCode);
            Assert.Equal(3, (await post.Content.ReadFromJsonAsync<JsonElement>()).GetProperty("saved").GetInt32());

            var latest = await GetAsync(client, jwt, $"/api/devices/{deviceId}/climate/latest");
            Assert.Equal(HttpStatusCode.OK, latest.StatusCode);
            var latestBody = await latest.Content.ReadFromJsonAsync<JsonElement>();
            Assert.Equal(22.4, latestBody.GetProperty("temperatureC").GetDouble(), 2);
            Assert.Equal(73, latestBody.GetProperty("batteryPercent").GetInt32());

            var history = await GetAsync(client, jwt, $"/api/devices/{deviceId}/climate");
            Assert.Equal(HttpStatusCode.OK, history.StatusCode);
            var points = await history.Content.ReadFromJsonAsync<JsonElement>();
            Assert.Equal(3, points.GetArrayLength());
            // rosnaco po czasie pomiaru (najstarszy = ageSeconds 1200)
            Assert.Equal(21.0, points[0].GetProperty("temperatureC").GetDouble(), 2);
            Assert.Equal(22.4, points[2].GetProperty("temperatureC").GetDouble(), 2);
        }

        [Fact]
        public async Task PostReadings_WithoutApiKey_Returns401()
        {
            using var factory = new CustomWebApplicationFactory();
            var client = CreateClient(factory);

            var response = await PostReadingsAsync(client, null, new { readings = new[] { new { ageSeconds = 0, temperatureC = 20.0, humidityPct = 40.0 } } });

            Assert.Equal(HttpStatusCode.Unauthorized, response.StatusCode);
        }

        [Theory]
        [InlineData("""{"readings":[]}""")]
        [InlineData("""{"readings":[{"ageSeconds":0,"temperatureC":20.0}]}""")]
        [InlineData("""{"readings":[{"ageSeconds":0,"temperatureC":20.0,"humidityPct":140.0}]}""")]
        [InlineData("""{"readings":[{"ageSeconds":-5,"temperatureC":20.0,"humidityPct":40.0}]}""")]
        [InlineData("""{"readings":[{"ageSeconds":0,"temperatureC":500.0,"humidityPct":40.0}]}""")]
        public async Task PostReadings_InvalidPayload_Returns400(string rawBody)
        {
            using var factory = new CustomWebApplicationFactory();
            var client = CreateClient(factory);
            var jwt = await RegisterAndLoginAsync(client);
            var (apiKey, _) = await PairDeviceAsync(client, jwt);

            var request = new HttpRequestMessage(HttpMethod.Post, "/api/device-climate/readings")
            {
                Content = new StringContent(rawBody, System.Text.Encoding.UTF8, "application/json")
            };
            request.Headers.Add("X-Api-Key", apiKey);
            var response = await client.SendAsync(request);

            Assert.Equal(HttpStatusCode.BadRequest, response.StatusCode);
        }

        [Fact]
        public async Task OtherUser_CannotReadDeviceClimate()
        {
            using var factory = new CustomWebApplicationFactory();
            var client = CreateClient(factory);
            var ownerJwt = await RegisterAndLoginAsync(client);
            var (apiKey, deviceId) = await PairDeviceAsync(client, ownerJwt);
            await PostReadingsAsync(client, apiKey, new { readings = new[] { new { ageSeconds = 0, temperatureC = 20.0, humidityPct = 40.0 } } });

            var otherJwt = await RegisterAndLoginAsync(client);

            Assert.Equal(HttpStatusCode.NotFound, (await GetAsync(client, otherJwt, $"/api/devices/{deviceId}/climate/latest")).StatusCode);
            Assert.Equal(HttpStatusCode.NotFound, (await GetAsync(client, otherJwt, $"/api/devices/{deviceId}/climate")).StatusCode);
        }

        private static Task<HttpResponseMessage> SendAsync(HttpClient client, string jwt, HttpMethod method, string url)
        {
            var request = new HttpRequestMessage(method, url);
            request.Headers.Authorization = new AuthenticationHeaderValue("Bearer", jwt);
            return client.SendAsync(request);
        }

        [Fact]
        public async Task DeletePermanently_ActiveDevice_Returns409()
        {
            using var factory = new CustomWebApplicationFactory();
            var client = CreateClient(factory);
            var jwt = await RegisterAndLoginAsync(client);
            var (_, deviceId) = await PairDeviceAsync(client, jwt);

            var response = await SendAsync(client, jwt, HttpMethod.Delete, $"/api/devices/{deviceId}/permanent");

            Assert.Equal(HttpStatusCode.Conflict, response.StatusCode);
        }

        [Fact]
        public async Task DeletePermanently_RevokedDevice_RemovesDeviceAndHistory()
        {
            using var factory = new CustomWebApplicationFactory();
            var client = CreateClient(factory);
            var jwt = await RegisterAndLoginAsync(client);
            var (apiKey, deviceId) = await PairDeviceAsync(client, jwt);
            await PostReadingsAsync(client, apiKey, new { readings = new[] { new { ageSeconds = 0, temperatureC = 20.0, humidityPct = 40.0 } } });

            (await SendAsync(client, jwt, HttpMethod.Delete, $"/api/devices/{deviceId}")).EnsureSuccessStatusCode(); // revoke
            var delete = await SendAsync(client, jwt, HttpMethod.Delete, $"/api/devices/{deviceId}/permanent");
            Assert.Equal(HttpStatusCode.NoContent, delete.StatusCode);

            Assert.Equal(HttpStatusCode.NotFound, (await GetAsync(client, jwt, $"/api/devices/{deviceId}/climate/latest")).StatusCode);
            var devices = await (await GetAsync(client, jwt, "/api/devices")).Content.ReadFromJsonAsync<JsonElement>();
            Assert.Equal(0, devices.GetArrayLength());
        }

        [Fact]
        public async Task DeletePermanently_OtherUsersDevice_Returns404()
        {
            using var factory = new CustomWebApplicationFactory();
            var client = CreateClient(factory);
            var ownerJwt = await RegisterAndLoginAsync(client);
            var (_, deviceId) = await PairDeviceAsync(client, ownerJwt);
            (await SendAsync(client, ownerJwt, HttpMethod.Delete, $"/api/devices/{deviceId}")).EnsureSuccessStatusCode();

            var otherJwt = await RegisterAndLoginAsync(client);
            var response = await SendAsync(client, otherJwt, HttpMethod.Delete, $"/api/devices/{deviceId}/permanent");

            Assert.Equal(HttpStatusCode.NotFound, response.StatusCode);
        }

        [Fact]
        public async Task History_RangeTooLong_Returns400()
        {
            using var factory = new CustomWebApplicationFactory();
            var client = CreateClient(factory);
            var jwt = await RegisterAndLoginAsync(client);
            var (_, deviceId) = await PairDeviceAsync(client, jwt);

            var response = await GetAsync(client, jwt,
                $"/api/devices/{deviceId}/climate?from=2026-01-01T00:00:00Z&to=2026-03-01T00:00:00Z");

            Assert.Equal(HttpStatusCode.BadRequest, response.StatusCode);
        }
    }
}

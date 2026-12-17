using Microsoft.EntityFrameworkCore;
using NoteEz_Server.Data;
using NoteEz_Server.Models;
using NoteEz_Server.Services;
using Xunit;

namespace NoteEz_Server.Tests.Unit
{
    public class BudgetServiceTests
    {
        private static AppDbContext NewDb()
        {
            var options = new DbContextOptionsBuilder<AppDbContext>()
                .UseInMemoryDatabase(Guid.NewGuid().ToString())
                .Options;
            return new AppDbContext(options);
        }

        private static async Task<Guid> NewUserAsync(AppDbContext db)
        {
            var id = Guid.NewGuid();
            db.Users.Add(new User
            {
                Id = id,
                Username = "user_" + id.ToString("N")[..8],
                Email = id + "@example.com",
                PasswordHash = "x"
            });
            await db.SaveChangesAsync();
            return id;
        }

        private static async Task<Guid> NewGroupAsync(AppDbContext db, Guid ownerId, params Guid[] otherMembers)
        {
            var groupId = Guid.NewGuid();
            db.Groups.Add(new Group { Id = groupId, Name = "Grupa", CreatedAt = DateTime.UtcNow, CreatedByUserId = ownerId });
            db.GroupMembers.Add(new GroupMember { Id = Guid.NewGuid(), GroupId = groupId, UserId = ownerId, Role = GroupRole.Owner, JoinedAt = DateTime.UtcNow });
            foreach (var memberId in otherMembers)
                db.GroupMembers.Add(new GroupMember { Id = Guid.NewGuid(), GroupId = groupId, UserId = memberId, Role = GroupRole.Member, JoinedAt = DateTime.UtcNow });
            await db.SaveChangesAsync();
            return groupId;
        }

        [Fact]
        public async Task UpdateCategoryAsync_OwnerCanUpdateNameIconColor()
        {
            await using var db = NewDb();
            var service = new BudgetService(db);
            var userId = await NewUserAsync(db);
            var category = await service.CreateCategoryAsync(userId, new CreateBudgetCategoryRequest("Jedzenie", null, null, null));

            var updated = await service.UpdateCategoryAsync(userId, category.Id,
                new UpdateBudgetCategoryRequest("Jedzenie i picie", "cup", "#112233"));

            Assert.Equal("Jedzenie i picie", updated.Name);
            Assert.Equal("cup", updated.Icon);
            Assert.Equal("#112233", updated.Color);
        }

        [Fact]
        public async Task UpdateCategoryAsync_OtherUsersPersonalCategory_Throws()
        {
            await using var db = NewDb();
            var service = new BudgetService(db);
            var owner = await NewUserAsync(db);
            var attacker = await NewUserAsync(db);
            var category = await service.CreateCategoryAsync(owner, new CreateBudgetCategoryRequest("Jedzenie", null, null, null));

            await Assert.ThrowsAsync<UnauthorizedAccessException>(() =>
                service.UpdateCategoryAsync(attacker, category.Id, new UpdateBudgetCategoryRequest("Haha", null, null)));
        }

        [Fact]
        public async Task UpdateCategoryAsync_GroupMemberCanUpdateGroupCategory()
        {
            await using var db = NewDb();
            var service = new BudgetService(db);
            var owner = await NewUserAsync(db);
            var member = await NewUserAsync(db);
            var groupId = await NewGroupAsync(db, owner, member);
            var category = await service.CreateCategoryAsync(owner, new CreateBudgetCategoryRequest("Czynsz", null, null, groupId));

            var updated = await service.UpdateCategoryAsync(member, category.Id,
                new UpdateBudgetCategoryRequest("Czynsz i media", null, null));

            Assert.Equal("Czynsz i media", updated.Name);
        }

        [Fact]
        public async Task UpdateCategoryAsync_NonMemberOfGroup_Throws()
        {
            await using var db = NewDb();
            var service = new BudgetService(db);
            var owner = await NewUserAsync(db);
            var outsider = await NewUserAsync(db);
            var groupId = await NewGroupAsync(db, owner);
            var category = await service.CreateCategoryAsync(owner, new CreateBudgetCategoryRequest("Czynsz", null, null, groupId));

            await Assert.ThrowsAsync<UnauthorizedAccessException>(() =>
                service.UpdateCategoryAsync(outsider, category.Id, new UpdateBudgetCategoryRequest("X", null, null)));
        }

        [Fact]
        public async Task DeleteCategoryAsync_UnusedCategory_RemovesIt()
        {
            await using var db = NewDb();
            var service = new BudgetService(db);
            var userId = await NewUserAsync(db);
            var category = await service.CreateCategoryAsync(userId, new CreateBudgetCategoryRequest("Jedzenie", null, null, null));

            await service.DeleteCategoryAsync(userId, category.Id);

            Assert.Empty(await db.BudgetCategories.ToListAsync());
        }

        [Fact]
        public async Task DeleteCategoryAsync_CategoryUsedByEntry_ThrowsAndKeepsCategory()
        {
            await using var db = NewDb();
            var service = new BudgetService(db);
            var userId = await NewUserAsync(db);
            var category = await service.CreateCategoryAsync(userId, new CreateBudgetCategoryRequest("Jedzenie", null, null, null));
            await service.CreateEntryAsync(userId, new CreateBudgetEntryRequest(
                null, category.Id, BudgetEntryType.Expense, 10m, "PLN", null, DateOnly.FromDateTime(DateTime.UtcNow)));

            await Assert.ThrowsAsync<InvalidOperationException>(() => service.DeleteCategoryAsync(userId, category.Id));
            Assert.Single(await db.BudgetCategories.ToListAsync());
        }

        [Fact]
        public async Task DeleteCategoryAsync_OtherUsersCategory_Throws()
        {
            await using var db = NewDb();
            var service = new BudgetService(db);
            var owner = await NewUserAsync(db);
            var attacker = await NewUserAsync(db);
            var category = await service.CreateCategoryAsync(owner, new CreateBudgetCategoryRequest("Jedzenie", null, null, null));

            await Assert.ThrowsAsync<UnauthorizedAccessException>(() => service.DeleteCategoryAsync(attacker, category.Id));
        }

        [Fact]
        public async Task UpdateRecurringAsync_OwnerCanUpdateAmountAndSchedule()
        {
            await using var db = NewDb();
            var service = new BudgetService(db);
            var userId = await NewUserAsync(db);
            var category = await service.CreateCategoryAsync(userId, new CreateBudgetCategoryRequest("Czynsz", null, null, null));
            var recurring = await service.CreateRecurringAsync(userId, new CreateRecurringBudgetEntryRequest(
                null, category.Id, BudgetEntryType.Expense, 1000m, "PLN", "Czynsz", RecurringFrequency.Monthly,
                DateOnly.FromDateTime(DateTime.UtcNow)));

            var newDueDate = DateOnly.FromDateTime(DateTime.UtcNow).AddDays(14);
            var updated = await service.UpdateRecurringAsync(userId, recurring.Id, new UpdateRecurringBudgetEntryRequest(
                category.Id, BudgetEntryType.Expense, 1200m, "PLN", "Czynsz podwyzszony", RecurringFrequency.Weekly,
                newDueDate, true));

            Assert.Equal(1200m, updated.Amount);
            Assert.Equal("Czynsz podwyzszony", updated.Description);
            Assert.Equal("Weekly", updated.Frequency);
            Assert.Equal(newDueDate, updated.NextDueDate);
        }

        [Fact]
        public async Task UpdateRecurringAsync_OtherUsersPersonalRecurring_Throws()
        {
            await using var db = NewDb();
            var service = new BudgetService(db);
            var owner = await NewUserAsync(db);
            var attacker = await NewUserAsync(db);
            var category = await service.CreateCategoryAsync(owner, new CreateBudgetCategoryRequest("Czynsz", null, null, null));
            var recurring = await service.CreateRecurringAsync(owner, new CreateRecurringBudgetEntryRequest(
                null, category.Id, BudgetEntryType.Expense, 1000m, "PLN", "Czynsz", RecurringFrequency.Monthly,
                DateOnly.FromDateTime(DateTime.UtcNow)));

            await Assert.ThrowsAsync<UnauthorizedAccessException>(() =>
                service.UpdateRecurringAsync(attacker, recurring.Id, new UpdateRecurringBudgetEntryRequest(
                    category.Id, BudgetEntryType.Expense, 1200m, "PLN", null, RecurringFrequency.Monthly,
                    DateOnly.FromDateTime(DateTime.UtcNow), true)));
        }

        [Fact]
        public async Task UpdateRecurringAsync_CategoryFromDifferentGroup_Throws()
        {
            await using var db = NewDb();
            var service = new BudgetService(db);
            var userId = await NewUserAsync(db);
            var personalCategory = await service.CreateCategoryAsync(userId, new CreateBudgetCategoryRequest("Jedzenie", null, null, null));
            var groupId = await NewGroupAsync(db, userId);
            var groupCategory = await service.CreateCategoryAsync(userId, new CreateBudgetCategoryRequest("Czynsz", null, null, groupId));
            var recurring = await service.CreateRecurringAsync(userId, new CreateRecurringBudgetEntryRequest(
                null, personalCategory.Id, BudgetEntryType.Expense, 50m, "PLN", null, RecurringFrequency.Monthly,
                DateOnly.FromDateTime(DateTime.UtcNow)));

            // Wpis osobisty (GroupId == null), proba podstawienia kategorii z innego budzetu (grupowego).
            await Assert.ThrowsAsync<InvalidOperationException>(() =>
                service.UpdateRecurringAsync(userId, recurring.Id, new UpdateRecurringBudgetEntryRequest(
                    groupCategory.Id, BudgetEntryType.Expense, 50m, "PLN", null, RecurringFrequency.Monthly,
                    DateOnly.FromDateTime(DateTime.UtcNow), true)));
        }
    }
}

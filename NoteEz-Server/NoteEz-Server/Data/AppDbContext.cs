using Microsoft.EntityFrameworkCore;
using NoteEz_Server.Models;

namespace NoteEz_Server.Data
{
    public class AppDbContext : DbContext
    {
        public AppDbContext(DbContextOptions<AppDbContext> options)
        : base(options) 
        { 
        }

        public DbSet<Note> Notes { get; set; }
        public DbSet<NoteAudio> NoteAudios { get; set; }
        public DbSet<NoteDrawing> NoteDrawings { get; set; }
        public DbSet<User> Users { get; set; }
        public DbSet<RefreshToken> RefreshTokens { get; set; }
        public DbSet<Device> Devices { get; set; }
        public DbSet<PairingCode> PairingCodes { get; set; }
        public DbSet<PendingRegistration> PendingRegistrations { get; set; }
        public DbSet<PasswordResetToken> PasswordResetTokens { get; set; }
        public DbSet<Group> Groups { get; set; }
        public DbSet<GroupMember> GroupMembers { get; set; }
        public DbSet<GroupInvite> GroupInvites { get; set; }
        public DbSet<Notification> Notifications { get; set; }
        public DbSet<BudgetCategory> BudgetCategories { get; set; }
        public DbSet<BudgetEntry> BudgetEntries { get; set; }
        public DbSet<RecurringBudgetEntry> RecurringBudgetEntries { get; set; }
        public DbSet<ClimateReading> ClimateReadings { get; set; }

        protected override void OnModelCreating(ModelBuilder modelBuilder)
        {
            // pomiary znikaja razem z urzadzeniem (np. przy usuwaniu konta); revoke ich nie rusza
            modelBuilder.Entity<ClimateReading>()
                .HasOne(c => c.Device)
                .WithMany()
                .HasForeignKey(c => c.DeviceId)
                .OnDelete(DeleteBehavior.Cascade);

            modelBuilder.Entity<ClimateReading>()
                .HasIndex(c => new { c.DeviceId, c.MeasuredAt });

            modelBuilder.Entity<Note>()
                .HasMany(n => n.Drawings)
                .WithOne(i => i.Note)
                .HasForeignKey(i => i.NoteId)
                .OnDelete(DeleteBehavior.Cascade);

            modelBuilder.Entity<Note>()
                .HasMany(n => n.AudioClips)
                .WithOne(a => a.Note)
                .HasForeignKey(a => a.NoteId)
                .OnDelete(DeleteBehavior.Cascade);

            // Postgres nie ma odpowiednika SQL Serverowego auto-generowanego "rowversion" -
            // IsRowVersion() zakladalby, ze baza sama wypelnia te kolumne (ValueGeneratedOnAddOrUpdate),
            // a Postgres tego nie robi, wiec insert wywalalby sie na NOT NULL. Zamiast tego aplikacja
            // sama generuje nowa wartosc przy kazdym zapisie (patrz NoteService.NewRowVersion()).
            modelBuilder.Entity<Note>()
                .Property(n => n.RowVersion)
                .IsConcurrencyToken()
                .ValueGeneratedNever();

            modelBuilder.Entity<Note>()
                .HasOne(n => n.Group)
                .WithMany(g => g.Notes)
                .HasForeignKey(n => n.GroupId)
                .OnDelete(DeleteBehavior.SetNull);

            modelBuilder.Entity<GroupMember>()
                .HasIndex(m => new { m.GroupId, m.UserId })
                .IsUnique();

            modelBuilder.Entity<GroupMember>()
                .HasOne(m => m.Group)
                .WithMany(g => g.Members)
                .HasForeignKey(m => m.GroupId)
                .OnDelete(DeleteBehavior.Cascade);

            modelBuilder.Entity<GroupMember>()
                .HasOne(m => m.User)
                .WithMany()
                .HasForeignKey(m => m.UserId)
                .OnDelete(DeleteBehavior.Cascade);

            modelBuilder.Entity<GroupInvite>()
                .HasOne(i => i.Group)
                .WithMany(g => g.Invites)
                .HasForeignKey(i => i.GroupId)
                .OnDelete(DeleteBehavior.Cascade);

            modelBuilder.Entity<GroupInvite>()
                .HasOne(i => i.InvitedUser)
                .WithMany()
                .HasForeignKey(i => i.InvitedUserId)
                .OnDelete(DeleteBehavior.Cascade);

            modelBuilder.Entity<BudgetCategory>()
                .HasOne(c => c.Group)
                .WithMany()
                .HasForeignKey(c => c.GroupId)
                .OnDelete(DeleteBehavior.Cascade);

            modelBuilder.Entity<BudgetCategory>()
                .HasOne(c => c.User)
                .WithMany()
                .HasForeignKey(c => c.UserId)
                .OnDelete(DeleteBehavior.Cascade);

            modelBuilder.Entity<BudgetEntry>()
                .HasOne(e => e.Group)
                .WithMany()
                .HasForeignKey(e => e.GroupId)
                .OnDelete(DeleteBehavior.Cascade);

            // Restrict (nie Cascade) - unika konfliktu wielu sciezek kaskadowych z Group
            // (Group -> BudgetCategory -> BudgetEntry i Group -> BudgetEntry jednoczesnie).
            modelBuilder.Entity<BudgetEntry>()
                .HasOne(e => e.Category)
                .WithMany()
                .HasForeignKey(e => e.CategoryId)
                .OnDelete(DeleteBehavior.Restrict);

            modelBuilder.Entity<BudgetEntry>()
                .HasOne(e => e.CreatedByUser)
                .WithMany()
                .HasForeignKey(e => e.CreatedByUserId)
                .OnDelete(DeleteBehavior.Restrict);

            modelBuilder.Entity<RecurringBudgetEntry>()
                .HasOne(e => e.Group)
                .WithMany()
                .HasForeignKey(e => e.GroupId)
                .OnDelete(DeleteBehavior.Cascade);

            modelBuilder.Entity<RecurringBudgetEntry>()
                .HasOne(e => e.Category)
                .WithMany()
                .HasForeignKey(e => e.CategoryId)
                .OnDelete(DeleteBehavior.Restrict);

            modelBuilder.Entity<RecurringBudgetEntry>()
                .HasOne(e => e.CreatedByUser)
                .WithMany()
                .HasForeignKey(e => e.CreatedByUserId)
                .OnDelete(DeleteBehavior.Restrict);
        }

    }
}

#include <noteservice.h>
#include "adminservice.h"
#include "sessionmanager.h"

#include <QCoreApplication>
#include <QByteArray>
#include <QDebug>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QVariant>

namespace {

struct TestRunner {
    int failureCount = 0;
    bool verify(bool passed, const QString &description)
    {
        if (passed) {
            qInfo().noquote() << "PASS:" << description;
        } else {
            qCritical().noquote() << "FAIL:" << description;
            ++failureCount;
        }
        return passed;
    }
};

//creates temporary tables that simulate the PostgreSQL schema
bool createTestTables(QSqlDatabase &database, TestRunner &testRunner)
{
    QSqlQuery query(database);
    const bool foreignKeysEnabled = testRunner.verify(query.exec("PRAGMA foreign_keys = ON"), "Enable foreign key checks");
    const bool usersCreated = testRunner.verify(query.exec("CREATE TABLE IF NOT EXISTS users (user_id INTEGER PRIMARY KEY AUTOINCREMENT, username VARCHAR(50) NOT NULL UNIQUE, password_hash TEXT NOT NULL, role VARCHAR(10) NOT NULL DEFAULT 'Student' CHECK (role IN ('Student', 'Admin')), created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP)"), "Create temporary users table");
    const bool notesCreated = testRunner.verify(query.exec("CREATE TABLE notes (note_id INTEGER PRIMARY KEY AUTOINCREMENT, user_id INTEGER NOT NULL REFERENCES users(user_id), title VARCHAR(200) NOT NULL, content TEXT NOT NULL, category VARCHAR(100), visibility VARCHAR(10) NOT NULL CHECK (visibility IN ('Public', 'Private')), updated_at DATETIME DEFAULT CURRENT_TIMESTAMP)"), "Create temporary notes table");
    return foreignKeysEnabled && usersCreated && notesCreated;
}

//returns the number of users stored in the test database
int countNotes(QSqlDatabase &database)
{
    QSqlQuery query(database);
    if (!query.exec("SELECT COUNT(*) FROM notes") || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

bool containsNote(const QList<NoteSummary> &notes, int noteId)
{
    for (const NoteSummary &note : notes) {
        if (note.noteId == noteId) {
            return true;
        }
    }
    return false;
}

void runInvalidNoteTests(QSqlDatabase &db, int validUserId, TestRunner &testRunner)
{
    struct BadNoteCase {
        const char *description;
        int userId;
        NoteDraft draft;
        QString expectedError;
    };

    const BadNoteCase cases[] = {
        {"Reject note creation when signed out (invalid userId)", -1, {"Valid Title", "Valid content", "Computer Science", "Public"}, "You must be signed in to save a note."},
        {"Reject empty note title", validUserId, {"", "Valid content", "Computer Science", "Public"}, "Please enter a note title."},
        {"Reject whitespace-only note title", validUserId, {"    ", "Valid content", "Computer Science", "Public"}, "Please enter a note title."},
        {"Reject note title exceeding 200 characters", validUserId, {QString(201, 'A'), "Valid content", "Computer Science", "Public"}, "The note title cannot exceed 200 characters."},
        {"Reject empty note content", validUserId, {"Valid Title", "", "Computer Science", "Public"}, "Please enter note content."},
        {"Reject whitespace-only note content", validUserId, {"Valid Title", "   \n\t  ", "Computer Science", "Public"}, "Please enter note content."},
        {"Reject invalid category", validUserId, {"Valid Title", "Valid content", "Astrology", "Public"}, "Please select a valid course/category."},
        {"Reject invalid visibility option", validUserId, {"Valid Title", "Valid content", "Computer Science", "Unlisted"}, "Please select Public or Private visibility."}
    };

    for (const BadNoteCase &testCase : cases) {
        const NoteSaveResult result = NoteService::saveNewNote(db, testCase.userId, testCase.draft);
        testRunner.verify(!result.success && result.noteId == -1 && result.message == testCase.expectedError && countNotes(db) == 0, QString::fromUtf8(testCase.description));
    }

    // Reject creation when userId does not exist in users table (foreign key enforcement)
    const NoteDraft validDraft{"Orphan Note", "No matching user row", "Science", "Private"};
    const NoteSaveResult fkResult = NoteService::saveNewNote(db, 9999, validDraft);
    testRunner.verify(!fkResult.success && fkResult.noteId == -1 && countNotes(db) == 0, "Reject note creation for nonexistent user_id foreign key");
}

int insertTestUser(QSqlDatabase &database, const QString &username, const QString &role = "Student")
{
    QSqlQuery query(database);
    query.prepare("INSERT INTO users (username, password_hash, role) VALUES (:username, 'dummy_hash', :role)");
    query.bindValue(":username", username);
    query.bindValue(":role", role);
    if (!query.exec()) {
        return -1;
    }
    return query.lastInsertId().toInt();
}

void runNoteCreationAndRetrievalTests(QSqlDatabase &db, int ownerId, int otherUserId, TestRunner &testRunner)
{
    // 1. Create a valid public note, also tests whitespace trimming
    const NoteDraft publicDraft{"  DSA Notes  ", "sometimes i wish i had a different major", "Computer Science", "Public"};
    const NoteSaveResult publicSave = NoteService::saveNewNote(db, ownerId, publicDraft);
    testRunner.verify(publicSave.success && publicSave.noteId > 0 && publicSave.message == "Note saved successfully." && countNotes(db) == 1, "Create valid public note and persist in database");

    // 2. Create a valid private note for the same user
    const NoteDraft privateDraft{"Fursona ideas", "i think a crow would be cool actually", "Mathematics", "Private"};
    const NoteSaveResult privateSave = NoteService::saveNewNote(db, ownerId, privateDraft);
    testRunner.verify(privateSave.success && privateSave.noteId > publicSave.noteId && countNotes(db) == 2, "Create valid private note and persist in database");

    // 3. Create a public note owned by a second user to verify isolation
    const NoteDraft otherUserPublicDraft{"World History Summary", "The Industrial Revolution and Its Consequences.", "History", "Public"};
    const NoteSaveResult otherSave = NoteService::saveNewNote(db, otherUserId, otherUserPublicDraft);
    testRunner.verify(otherSave.success && otherSave.noteId > 0 && countNotes(db) == 3, "Create public note for second user");

    // 4. Retrieve current user's notes (includes both public and private, excludes other users, ordered DESC)
    const NoteLoadResult ownerNotes = NoteService::loadUserNotes(db, ownerId);
    const bool ownerNotesCorrect = ownerNotes.success && ownerNotes.notes.size() == 2 && ownerNotes.notes[0].noteId == privateSave.noteId && ownerNotes.notes[0].title == "Fursona ideas" && ownerNotes.notes[0].visibility == "Private" && ownerNotes.notes[1].noteId == publicSave.noteId && ownerNotes.notes[1].title == "DSA Notes" && ownerNotes.notes[1].visibility == "Public";
    testRunner.verify(ownerNotesCorrect, "Retrieve current user's public and private notes while excluding other users' notes");

    // 5. Reject loading user notes when signed out
    const NoteLoadResult unauthLoad = NoteService::loadUserNotes(db, -1);
    testRunner.verify(!unauthLoad.success && unauthLoad.notes.isEmpty(), "Reject loading user notes without a valid user_id");

    // 6. Retrieve public notes and verify private note exclusion
    const NoteLoadResult publicNotes = NoteService::loadPublicNotes(db);
    bool containsPrivateNote = false;
    for (const NoteSummary &note : publicNotes.notes) {
        if (note.visibility != "Public" || note.noteId == privateSave.noteId) {
            containsPrivateNote = true;
            break;
        }
    }
    testRunner.verify(publicNotes.success && publicNotes.notes.size() == 2 && !containsPrivateNote && publicNotes.notes[0].noteId == otherSave.noteId && publicNotes.notes[1].noteId == publicSave.noteId, "Retrieve only Public notes and exclude Private notes from public results");
}

void runNoteEditAndDeletionTests(QSqlDatabase &db, int ownerId, int intruderId, TestRunner &testRunner)
{
    // Seed a private note owned by ownerId
    const NoteDraft initialDraft{"Draft Essay", "The", "English", "Private"};
    const NoteSaveResult created = NoteService::saveNewNote(db, ownerId, initialDraft);
    if (!testRunner.verify(created.success && created.noteId > 0, "Create note for edit and deletion tests")) {
        return;
    }
    const int targetNoteId = created.noteId;
    const int countBeforeEdits = countNotes(db);

    // 1. Prevent unauthorized editing by another user
    const NoteDraft maliciousEdit{"Hacked Title", "every slur i can think of", "Other", "Public"};
    const NoteSaveResult unauthEdit = NoteService::updateNote(db, intruderId, targetNoteId, maliciousEdit);
    testRunner.verify(!unauthEdit.success && unauthEdit.message == "Note not found or access denied.", "Prevent unauthorized user from editing another user's note");
    // Verify original note data remained unchanged in database
    const NoteLoadResult afterFailedEdit = NoteService::loadUserNotes(db, ownerId);
    bool originalIntact = false;
    for (const NoteSummary &note : afterFailedEdit.notes) {
        if (note.noteId == targetNoteId && note.title == "Draft Essay" && note.content == "The" && note.category == "English" && note.visibility == "Private") {
            originalIntact = true;
            break;
        }
    }
    testRunner.verify(originalIntact, "Confirm unauthorized edit did not alter stored note in database");

    // 2. Reject invalid edit data even from the rightful owner
    const NoteDraft invalidEdit{"", "Updated content", "English", "Public"};
    const NoteSaveResult invalidEditResult = NoteService::updateNote(db, ownerId, targetNoteId, invalidEdit);
    testRunner.verify(!invalidEditResult.success && invalidEditResult.message == "Please enter a note title.", "Reject invalid note data during edit");

    // 3. Allow owner to edit note and change visibility from Private to Public
    const NoteDraft validEdit{"  Final Published Essay  ", "yeah, my grade can tank a 0", "Science", "Public"};
    const NoteSaveResult validEditResult = NoteService::updateNote(db, ownerId, targetNoteId, validEdit);
    testRunner.verify(validEditResult.success && validEditResult.noteId == targetNoteId && validEditResult.message == "Note updated successfully.", "Allow note owner to edit note fields and visibility");
    // Verify persisted changes in both user notes and public notes
    const NoteLoadResult ownerNotesAfterEdit = NoteService::loadUserNotes(db, ownerId);
    bool updatedInUserNotes = false;
    for (const NoteSummary &note : ownerNotesAfterEdit.notes) {
        if (note.noteId == targetNoteId && note.title == "Final Published Essay" && note.content == "yeah, my grade can tank a 0" && note.category == "Science" && note.visibility == "Public") {
            updatedInUserNotes = true;
            break;
        }
    }
    const NoteLoadResult publicNotesAfterEdit = NoteService::loadPublicNotes(db);
    bool visibleInPublicNotes = false;
    for (const NoteSummary &note : publicNotesAfterEdit.notes) {
        if (note.noteId == targetNoteId && note.title == "Final Published Essay") {
            visibleInPublicNotes = true;
            break;
        }
    }
    testRunner.verify(updatedInUserNotes && visibleInPublicNotes, "Persist updated note fields and Public visibility in database");

    // 4. Prevent unauthorized deletion by another user
    const NoteSaveResult unauthDelete = NoteService::deleteNote(db, intruderId, targetNoteId);
    testRunner.verify(!unauthDelete.success && unauthDelete.message == "Note not found or access denied." && countNotes(db) == countBeforeEdits, "Prevent unauthorized user from deleting another user's note");

    // 5. Prevent deletion when signed out
    const NoteSaveResult signedOutDelete = NoteService::deleteNote(db, -1, targetNoteId);
    testRunner.verify(!signedOutDelete.success && signedOutDelete.message == "You must be logged in." && countNotes(db) == countBeforeEdits, "Prevent note deletion when user is not signed in");

    // 6. Allow owner to delete their own note and confirm removal from database
    const NoteSaveResult validDelete = NoteService::deleteNote(db, ownerId, targetNoteId);
    const NoteLoadResult ownerNotesAfterDelete = NoteService::loadUserNotes(db, ownerId);
    bool stillExistsInUserNotes = false;
    for (const NoteSummary &note : ownerNotesAfterDelete.notes) {
        if (note.noteId == targetNoteId) {
            stillExistsInUserNotes = true;
            break;
        }
    }
    testRunner.verify(validDelete.success && validDelete.noteId == targetNoteId && validDelete.message == "Note deleted successfully." && countNotes(db) == countBeforeEdits - 1 && !stillExistsInUserNotes, "Allow owner to delete note and persist removal from database");

    // 7. Reject deleting an already-deleted or nonexistent note
    const NoteSaveResult duplicateDelete = NoteService::deleteNote(db, ownerId, targetNoteId);
    testRunner.verify(!duplicateDelete.success && duplicateDelete.message == "Note not found or access denied.", "Reject deleting nonexistent or already deleted note");
}
} //namespace

void runAdditionalNoteTests(QSqlDatabase &db, int ownerId, int emptyUserId, TestRunner &testRunner)
{
    const NoteLoadResult emptyNotes = NoteService::loadUserNotes(db, emptyUserId);
    testRunner.verify(emptyNotes.success && emptyNotes.notes.isEmpty(), "Retrieve empty notes list for user without notes");
    const NoteDraft initialDraft{"Algorithm Notes", "Graph traversal and shortest paths", "Computer Science", "Public"};
    const NoteSaveResult created = NoteService::saveNewNote(db, ownerId, initialDraft);
    if (!testRunner.verify(created.success && created.noteId > 0, "Create note for additional visibility tests")) {
        return;
    }
    const int noteId = created.noteId;
    const int originalCount = countNotes(db);

    //verify that signed out users cannot edit notes
    const NoteDraft editedDraft{"Updated Algorithm Notes", "Breadth-first search", "Computer Science", "Private"};
    const NoteSaveResult signedOutEdit = NoteService::updateNote(db, -1, noteId, editedDraft);
    testRunner.verify(!signedOutEdit.success && countNotes(db) == originalCount, "Reject note editing without a valid user ID");

    //verify that invalid edits do not change stored data
    const NoteDraft invalidDraft{"", "Invalid content", "Computer Science", "Private"};
    const NoteSaveResult invalidEdit = NoteService::updateNote(db, ownerId, noteId, invalidDraft);
    const NoteLoadResult afterInvalidEdit = NoteService::loadUserNotes(db, ownerId);
    bool originalIntact = false;
    for (const NoteSummary &note : afterInvalidEdit.notes) {
        if (note.noteId == noteId && note.title == initialDraft.title && note.content == initialDraft.content && note.category == initialDraft.category && note.visibility == initialDraft.visibility) {
            originalIntact = true;
            break;
        }
    }
    testRunner.verify(!invalidEdit.success && afterInvalidEdit.success && originalIntact && countNotes(db) == originalCount, "Confirm rejected edit leaves original note unchanged");

    //verify initial public visibility
    const NoteLoadResult initialPublicNotes = NoteService::loadPublicNotes(db);
    testRunner.verify(initialPublicNotes.success && containsNote(initialPublicNotes.notes, noteId), "Confirm public note appears in public results");

    //change the note from public to private
    const NoteSaveResult privateUpdate = NoteService::updateNote(db, ownerId, noteId, editedDraft);
    testRunner.verify(privateUpdate.success && privateUpdate.noteId == noteId, "Change note visibility from Public to Private");
    const NoteLoadResult privatePublicResults = NoteService::loadPublicNotes(db);
    testRunner.verify(privatePublicResults.success && !containsNote(privatePublicResults.notes, noteId), "Exclude note from public results after changing to Private");
    const NoteLoadResult privateOwnerResults = NoteService::loadUserNotes(db, ownerId);
    bool privateNoteIntact = false;
    for (const NoteSummary &note : privateOwnerResults.notes) {
        if (note.noteId == noteId && note.title == editedDraft.title && note.content == editedDraft.content && note.category == editedDraft.category && note.visibility == "Private") {
            privateNoteIntact = true;
            break;
        }
    }
    testRunner.verify(privateOwnerResults.success && privateNoteIntact, "Confirm private note remains accessible to its owner");

    //change the note back to public before deleting it
    const NoteSaveResult publicUpdate = NoteService::updateNote(db, ownerId, noteId, initialDraft);
    const NoteLoadResult restoredPublicNotes = NoteService::loadPublicNotes(db);
    testRunner.verify(publicUpdate.success && restoredPublicNotes.success && containsNote(restoredPublicNotes.notes, noteId), "Restore note to public results after changing visibility");

    //verify deletion from both retrieval methods
    const NoteSaveResult deleted = NoteService::deleteNote(db, ownerId, noteId);
    const NoteLoadResult ownerNotesAfterDelete = NoteService::loadUserNotes(db, ownerId);
    const NoteLoadResult publicNotesAfterDelete = NoteService::loadPublicNotes(db);
    testRunner.verify(deleted.success && ownerNotesAfterDelete.success && !containsNote(ownerNotesAfterDelete.notes, noteId), "Remove deleted note from owner's notes");
    testRunner.verify(deleted.success && publicNotesAfterDelete.success && !containsNote(publicNotesAfterDelete.notes, noteId), "Remove deleted note from public results");
    testRunner.verify(countNotes(db) == originalCount - 1, "Confirm deletion persists in database");
}

void runAdminModerationTests(QSqlDatabase &db, int studentId, int adminId, TestRunner &testRunner)
{
    SessionManager &session = SessionManager::instance();
    session.clearSession();
    const NoteDraft publicDraft{"Database Systems", "Relational database concepts", "Computer Science", "Public"};
    const NoteDraft privateDraft{"Personal Study Notes", "Database exam preparation", "Computer Science", "Private"};
    const NoteSaveResult publicNote = NoteService::saveNewNote(db, studentId, publicDraft);
    const NoteSaveResult privateNote = NoteService::saveNewNote(db, studentId, privateDraft);
    if (!testRunner.verify(publicNote.success && privateNote.success && publicNote.noteId > 0 && privateNote.noteId > 0, "Create public and private notes for moderation tests")) {
        return;
    }
    const int originalCount = countNotes(db);

    //reject moderation access without an authenticated session
    testRunner.verify(!AdminService::isAuthorizedAdmin(db, adminId), "Reject Admin authorization without an active session");
    const AdminNotesResult signedOutResult = AdminService::loadPublicNotes(db, adminId);
    testRunner.verify(!signedOutResult.success && signedOutResult.notes.isEmpty(), "Reject moderation retrieval while signed out");

    //reject moderation access for student accounts
    session.startSession(studentId, "Student");
    testRunner.verify(!AdminService::isAuthorizedAdmin(db, studentId), "Reject Student authorization for moderation");
    const AdminNotesResult studentResult = AdminService::loadPublicNotes(db, studentId);
    testRunner.verify(!studentResult.success && studentResult.notes.isEmpty(), "Prevent Student from retrieving moderation notes");

    //reject a student attempting to use an admin ID
    testRunner.verify(!AdminService::isAuthorizedAdmin(db, adminId), "Reject Student attempting to impersonate an Admin ID");
    const AdminNotesResult spoofedIdResult = AdminService::loadPublicNotes(db, adminId);
    testRunner.verify(!spoofedIdResult.success && spoofedIdResult.notes.isEmpty(), "Prevent moderation retrieval using spoofed Admin ID");

    //verify that the database role must also be admin
    session.startSession(studentId, "Admin");
    testRunner.verify(!AdminService::isAuthorizedAdmin(db, studentId), "Reject forged Admin session when database role is Student");
    const AdminNotesResult forgedRoleResult = AdminService::loadPublicNotes(db, studentId);
    testRunner.verify(!forgedRoleResult.success && forgedRoleResult.notes.isEmpty(), "Prevent moderation retrieval with forged Admin role");

    //authorize an actual admin account
    session.startSession(adminId, "Admin");
    testRunner.verify(AdminService::isAuthorizedAdmin(db, adminId), "Authorize authenticated Admin with matching database role");
    testRunner.verify(!AdminService::isAuthorizedAdmin(db, studentId), "Reject mismatched user ID during Admin session");
    const AdminNotesResult adminResult = AdminService::loadPublicNotes(db, adminId);
    testRunner.verify(adminResult.success && containsNote(adminResult.notes, publicNote.noteId), "Allow Admin to retrieve another user's public note");
    testRunner.verify(adminResult.success && !containsNote(adminResult.notes, privateNote.noteId), "Exclude private notes from Admin moderation results");
    bool onlyPublicNotes = true;
    for (const NoteSummary &note : adminResult.notes) {
        if (note.visibility != "Public") {
            onlyPublicNotes = false;
            break;
        }
    }
    testRunner.verify(adminResult.success && onlyPublicNotes, "Confirm Admin moderation results contain only public notes");

    //reject moderation access after logout
    session.clearSession();
    testRunner.verify(!AdminService::isAuthorizedAdmin(db, adminId), "Revoke Admin authorization after logout");
    const AdminNotesResult loggedOutResult = AdminService::loadPublicNotes(db, adminId);
    testRunner.verify(!loggedOutResult.success && loggedOutResult.notes.isEmpty(), "Prevent moderation retrieval after Admin logout");
    testRunner.verify(countNotes(db) == originalCount, "Confirm moderation retrieval does not modify stored notes");
}

int main(int argc, char *argv[])
{
    QCoreApplication application(argc, argv);
    TestRunner testRunner;
    // Create a temporary directory for the test database
    QTemporaryDir tempDirectory;
    if (!testRunner.verify(tempDirectory.isValid(), "Create temporary test folder")) {
        return 1;
    }
    constexpr const char *connectionName = "studynotes_note_smoke";
    {
        QSqlDatabase testDatabase = QSqlDatabase::addDatabase("QSQLITE", connectionName);
        testDatabase.setDatabaseName(tempDirectory.filePath("note_test.sqlite"));
        if (!testRunner.verify(testDatabase.open(), "Open temporary test database")) {
            qCritical().noquote() << testDatabase.lastError().text();
        }
        else if (createTestTables(testDatabase, testRunner)) {
            // Seed two test users for ownership and visibility isolation tests
            const int primaryStudentId = insertTestUser(testDatabase, "student_owner");
            const int secondaryStudentId = insertTestUser(testDatabase, "student_other");
            const int emptyStudentId = insertTestUser(testDatabase, "student_empty");
            const int adminId = insertTestUser(testDatabase, "admin_user", "Admin");
            if (testRunner.verify(primaryStudentId > 0 && secondaryStudentId > 0 && emptyStudentId > 0 && adminId > 0, "Seed temporary test users")) {
                // 1. Invalid note creation cases
                runInvalidNoteTests(testDatabase, primaryStudentId, testRunner);
                // 2. Valid note creation, user note retrieval, and public/private visibility filtering
                runNoteCreationAndRetrievalTests(testDatabase, primaryStudentId, secondaryStudentId, testRunner);
                // 3. Note editing, unauthorized access blocking, deletion, and persistence
                runNoteEditAndDeletionTests(testDatabase, primaryStudentId, secondaryStudentId, testRunner);
                //additional CRUD and visibility tests
                runAdditionalNoteTests(testDatabase, primaryStudentId, emptyStudentId, testRunner);
                //admin moderation and authorization tests
                runAdminModerationTests(testDatabase, primaryStudentId, adminId, testRunner);
            }
        }
        testDatabase.close();
    }
    // Remove the temporary database connection
    QSqlDatabase::removeDatabase(connectionName);
    if (testRunner.failureCount == 0) {
        qInfo().noquote() << "ALL NOTE SERVICE SMOKE TESTS PASSED"; //still not sure why its called a smoke test
        return 0;
    }
    qCritical().noquote() << "TESTS FAILED:" << testRunner.failureCount;
    return 1;
}

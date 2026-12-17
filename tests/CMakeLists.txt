# Unit tests. CLAUDE.md Ã§8: this folder mirrors src/.

find_package(Qt6 REQUIRED COMPONENTS Test)

# Adds one Qt Test executable and registers it with CTest. Any extra arguments
# are treated as additional libraries to link (a widget test needs ShipApp).
function(add_ship_test target_name source_file)
    qt_add_executable(${target_name} ${source_file})
    target_link_libraries(${target_name} PRIVATE ShipCore Qt6::Test ${ARGN})

    # A test prints its results to the console, so it must never be a GUI app.
    set_target_properties(${target_name} PROPERTIES
        WIN32_EXECUTABLE FALSE
        MACOSX_BUNDLE    FALSE
    )

    add_test(NAME ${target_name} COMMAND ${target_name})
endfunction()

add_ship_test(tst_SqlStatementSplitter   core/tst_SqlStatementSplitter.cpp)
add_ship_test(tst_MigrationRunner        core/tst_MigrationRunner.cpp)
add_ship_test(tst_ImoNumberValidator     core/tst_ImoNumberValidator.cpp)
add_ship_test(tst_InstallationRepository core/tst_InstallationRepository.cpp)
add_ship_test(tst_VesselRepositoryScope  core/tst_VesselRepositoryScope.cpp)
add_ship_test(tst_VesselRepositoryWrites core/tst_VesselRepositoryWrites.cpp)
add_ship_test(tst_LookupItemRepository  core/tst_LookupItemRepository.cpp)

# step4-followups-spec.md §1: core has no screens. It reads the source files,
# so it needs to know where they are.
add_ship_test(tst_CoreHasNoWidgets      core/tst_CoreHasNoWidgets.cpp)
target_compile_definitions(tst_CoreHasNoWidgets PRIVATE
    SHIP_CORE_DIR="${CMAKE_SOURCE_DIR}/src/core")
add_ship_test(tst_VesselEditForm         app/tst_VesselEditForm.cpp ShipApp)
add_ship_test(tst_FirstRunRestore        app/tst_FirstRunRestore.cpp ShipApp)

add_ship_test(tst_AppSettingRepository  core/tst_AppSettingRepository.cpp)
add_ship_test(tst_ManagedFileStore      core/tst_ManagedFileStore.cpp)
add_ship_test(tst_SettingsPage          app/tst_SettingsPage.cpp ShipApp)
add_ship_test(tst_VesselAttachmentRoots core/tst_VesselAttachmentRoots.cpp)

# Step 15 Ã¢ÂÂ database backup & restore (database-backup-spec Ã§7).
add_ship_test(tst_DatabaseBackup        core/tst_DatabaseBackup.cpp)
add_ship_test(tst_BackupFileInspector   core/tst_BackupFileInspector.cpp)
add_ship_test(tst_RestoreSwap           core/tst_RestoreSwap.cpp)
add_ship_test(tst_AutomaticBackup       core/tst_AutomaticBackup.cpp)
add_ship_test(tst_AttachmentFolderSettings app/tst_AttachmentFolderSettings.cpp ShipApp)

# documents-discoverability-spec.md §7 â the copy before a database update,
# and the startup line that says why the daily backup did not run.
add_ship_test(tst_PreMigrationBackup    core/tst_PreMigrationBackup.cpp)
add_ship_test(tst_StartupNotice         app/tst_StartupNotice.cpp ShipApp)

add_ship_test(tst_ModuleRegistry        app/tst_ModuleRegistry.cpp ShipApp)
add_ship_test(tst_ShellLayout           app/tst_ShellLayout.cpp ShipApp)
add_ship_test(tst_WindowFits            app/tst_WindowFits.cpp ShipApp)
add_ship_test(tst_SettingsTabs           app/tst_SettingsTabs.cpp ShipApp)

# documents-editor-fixes-spec.md §1 â --data-dir. It reads the source files to
# check that no settings holder was left pointing at the real store.
add_ship_test(tst_DataDirectoryOption   app/tst_DataDirectoryOption.cpp ShipApp ShipDocuments)
target_compile_definitions(tst_DataDirectoryOption PRIVATE
    SHIP_SRC_DIR="${CMAKE_SOURCE_DIR}/src")

# documents-editor-fixes-spec.md §2.4 â one date format, in English, in every
# date editor and every date shown. It reads the source to find any that still
# spells out a format of its own.
add_ship_test(tst_HouseDateFormat       app/tst_HouseDateFormat.cpp ShipApp ShipDocuments)
target_compile_definitions(tst_HouseDateFormat PRIVATE
    SHIP_SRC_DIR="${CMAKE_SOURCE_DIR}/src")
add_ship_test(tst_Alerts                app/tst_Alerts.cpp ShipApp ShipCertificates)
add_ship_test(tst_VesselSelectorRefresh app/tst_VesselSelectorRefresh.cpp ShipApp)

add_ship_test(tst_CertificateListNumber
    modules/certificates/tst_CertificateListNumber.cpp ShipCertificates)

add_ship_test(tst_CertificateRepositoryScope
    modules/certificates/tst_CertificateRepositoryScope.cpp ShipCertificates)
add_ship_test(tst_CertificateRepositoryValidation
    modules/certificates/tst_CertificateRepositoryValidation.cpp ShipCertificates)
add_ship_test(tst_CertificateRepositoryWrites
    modules/certificates/tst_CertificateRepositoryWrites.cpp ShipCertificates)
add_ship_test(tst_CertificateEditForm
    modules/certificates/tst_CertificateEditForm.cpp ShipCertificates)
add_ship_test(tst_CertificateListWidget
    modules/certificates/tst_CertificateListWidget.cpp ShipCertificates)
add_ship_test(tst_CertificateListStatus
    modules/certificates/tst_CertificateListStatus.cpp ShipCertificates)
add_ship_test(tst_CertificateRenewal
    modules/certificates/tst_CertificateRenewal.cpp ShipCertificates)
add_ship_test(tst_CertificateExtension
    modules/certificates/tst_CertificateExtension.cpp ShipCertificates)
add_ship_test(tst_CertificateAttachment
    modules/certificates/tst_CertificateAttachment.cpp ShipCertificates)
add_ship_test(tst_CertificateAttachmentNaming
    modules/certificates/tst_CertificateAttachmentNaming.cpp ShipCertificates)
add_ship_test(tst_CertificateDeletion
    modules/certificates/tst_CertificateDeletion.cpp ShipCertificates)
add_ship_test(tst_EndorsementEditDelete
    modules/certificates/tst_EndorsementEditDelete.cpp ShipCertificates)
add_ship_test(tst_CertificateAttachmentFolders
    modules/certificates/tst_CertificateAttachmentFolders.cpp ShipCertificates)

add_ship_test(tst_AttachmentChooserFolder
    modules/certificates/tst_AttachmentChooserFolder.cpp ShipCertificates)

add_ship_test(tst_CertificateStateExpiry
    modules/certificates/tst_CertificateStateExpiry.cpp ShipCertificates)
add_ship_test(tst_CertificateStateSurvey
    modules/certificates/tst_CertificateStateSurvey.cpp ShipCertificates)
add_ship_test(tst_CertificateCategoryTabs
    modules/certificates/tst_CertificateCategoryTabs.cpp ShipCertificates)

# certificate-updates-spec.md §1, §2 and §5: the row of controls above the
# list, the count line, the empty state and the Attached column.
add_ship_test(tst_CertificateListFilterBar
    modules/certificates/tst_CertificateListFilterBar.cpp ShipCertificates)

add_ship_test(tst_CertificateListRows
    modules/certificates/tst_CertificateListRows.cpp ShipCertificates)

# certificate-updates-spec.md §3: one needsAttention(), and the badge and the
# ⚠ filter agreeing because they are the same call.
add_ship_test(tst_CertificateNeedsAttention
    modules/certificates/tst_CertificateNeedsAttention.cpp ShipCertificates ShipApp)

add_ship_test(tst_CertificateStateSurveyMatching
    modules/certificates/tst_CertificateStateSurveyMatching.cpp ShipCertificates)
add_ship_test(tst_CertificateAnniversaryDates
    modules/certificates/tst_CertificateAnniversaryDates.cpp ShipCertificates)
add_ship_test(tst_EndorsementRepository
    modules/certificates/tst_EndorsementRepository.cpp ShipCertificates)
add_ship_test(tst_EndorsementUi
    modules/certificates/tst_EndorsementUi.cpp ShipCertificates)

# These run the real migrations, so they need them compiled in.
ship_add_migrations(tst_InstallationRepository)
ship_add_migrations(tst_FirstRunRestore)
ship_add_migrations(tst_VesselRepositoryScope)
ship_add_migrations(tst_VesselRepositoryWrites)
ship_add_migrations(tst_LookupItemRepository)
ship_add_migrations(tst_AppSettingRepository)
ship_add_migrations(tst_DatabaseBackup)
ship_add_migrations(tst_BackupFileInspector)
ship_add_migrations(tst_RestoreSwap)
ship_add_migrations(tst_AutomaticBackup)
ship_add_migrations(tst_StartupNotice)
ship_add_migrations(tst_SettingsPage)
ship_add_migrations(tst_ModuleRegistry)
ship_add_migrations(tst_ShellLayout)
ship_add_migrations(tst_WindowFits)
ship_add_migrations(tst_SettingsTabs)
ship_add_migrations(tst_DataDirectoryOption)
ship_add_migrations(tst_Alerts)
ship_add_migrations(tst_VesselSelectorRefresh)
ship_add_migrations(tst_CertificateRepositoryScope)
ship_add_migrations(tst_CertificateRepositoryValidation)
ship_add_migrations(tst_CertificateRepositoryWrites)
ship_add_migrations(tst_CertificateListWidget)
ship_add_migrations(tst_CertificateListFilterBar)
ship_add_migrations(tst_CertificateListRows)
ship_add_migrations(tst_CertificateNeedsAttention)
ship_add_migrations(tst_CertificateCategoryTabs)
ship_add_migrations(tst_CertificateListStatus)
ship_add_migrations(tst_CertificateRenewal)
ship_add_migrations(tst_CertificateExtension)
ship_add_migrations(tst_CertificateAttachment)
ship_add_migrations(tst_CertificateAttachmentFolders)
ship_add_migrations(tst_CertificateAttachmentNaming)
ship_add_migrations(tst_CertificateDeletion)
ship_add_migrations(tst_EndorsementEditDelete)
ship_add_migrations(tst_VesselAttachmentRoots)
ship_add_migrations(tst_AttachmentFolderSettings)
ship_add_migrations(tst_EndorsementRepository)
ship_add_migrations(tst_EndorsementUi)

# Step 13: CSV import/export and the PDF statement
# (certificate-import-export-spec Ã§9).
add_ship_test(tst_CsvFile core/tst_CsvFile.cpp)
add_ship_test(tst_CertificateCsvFormat
    modules/certificates/tst_CertificateCsvFormat.cpp ShipCertificates)
add_ship_test(tst_CertificateCsvExport
    modules/certificates/tst_CertificateCsvExport.cpp ShipCertificates)
ship_add_migrations(tst_CertificateCsvExport)
add_ship_test(tst_CertificateCsvImport
    modules/certificates/tst_CertificateCsvImport.cpp ShipCertificates)
ship_add_migrations(tst_CertificateCsvImport)
add_ship_test(tst_CertificateCsvImportSurveys
    modules/certificates/tst_CertificateCsvImportSurveys.cpp ShipCertificates)
ship_add_migrations(tst_CertificateCsvImportSurveys)
add_ship_test(tst_CertificateReport
    modules/certificates/tst_CertificateReport.cpp ShipCertificates)
ship_add_migrations(tst_CertificateReport)
add_ship_test(tst_CertificateIoActions
    modules/certificates/tst_CertificateIoActions.cpp ShipCertificates)
ship_add_migrations(tst_CertificateIoActions)

# Certificate list usability fixes (certificate-list-usability-fixes.md).
add_ship_test(tst_CertificateListColumns
    modules/certificates/tst_CertificateListColumns.cpp ShipCertificates)
ship_add_migrations(tst_CertificateListColumns)
add_ship_test(tst_CertificateBulkDelete
    modules/certificates/tst_CertificateBulkDelete.cpp ShipCertificates)
ship_add_migrations(tst_CertificateBulkDelete)

# Document Management, step 1 Ã¢ÂÂ spaces, tree, editor, publishing
# (document-management-spec.md Ã§7).
add_ship_test(tst_DocumentMigrations
    modules/documents/tst_DocumentMigrations.cpp ShipDocuments)
add_ship_test(tst_DocumentSpaces
    modules/documents/tst_DocumentSpaces.cpp ShipDocuments)
add_ship_test(tst_DocumentTree
    modules/documents/tst_DocumentTree.cpp ShipDocuments)
add_ship_test(tst_DocumentPublishing
    modules/documents/tst_DocumentPublishing.cpp ShipDocuments)
add_ship_test(tst_DocumentImages
    modules/documents/tst_DocumentImages.cpp ShipDocuments)
add_ship_test(tst_WordPasteCleaner
    modules/documents/tst_WordPasteCleaner.cpp ShipDocuments)

# Document Management, step 2 Ã¢ÂÂ history, compare, restore
# (document-history-spec.md Ã§7).
add_ship_test(tst_DocumentDiff
    modules/documents/tst_DocumentDiff.cpp ShipDocuments)
add_ship_test(tst_DocumentHistory
    modules/documents/tst_DocumentHistory.cpp ShipDocuments)
ship_add_migrations(tst_DocumentHistory)

add_ship_test(tst_DocumentRevisionZero
    modules/documents/tst_DocumentRevisionZero.cpp ShipDocuments)
ship_add_migrations(tst_DocumentRevisionZero)

add_ship_test(tst_DocumentRevisionControl
    modules/documents/tst_DocumentRevisionControl.cpp ShipDocuments)
ship_add_migrations(tst_DocumentRevisionControl)

add_ship_test(tst_DocumentAppliesTo
    modules/documents/tst_DocumentAppliesTo.cpp ShipDocuments)
ship_add_migrations(tst_DocumentAppliesTo)

add_ship_test(tst_DocumentArchive
    modules/documents/tst_DocumentArchive.cpp ShipDocuments)
ship_add_migrations(tst_DocumentArchive)

add_ship_test(tst_DocumentReview
    modules/documents/tst_DocumentReview.cpp ShipDocuments)
ship_add_migrations(tst_DocumentReview)

add_ship_test(tst_DocumentSuperseded
    modules/documents/tst_DocumentSuperseded.cpp ShipDocuments)
ship_add_migrations(tst_DocumentSuperseded)

add_ship_test(tst_DocumentRegister
    modules/documents/tst_DocumentRegister.cpp ShipDocuments)
ship_add_migrations(tst_DocumentRegister)

add_ship_test(tst_DocumentDiffRendering
    modules/documents/tst_DocumentDiffRendering.cpp ShipDocuments)
add_ship_test(tst_DocumentHistoryUi
    modules/documents/tst_DocumentHistoryUi.cpp ShipDocuments)
ship_add_migrations(tst_DocumentHistoryUi)
add_ship_test(tst_DocumentRestore
    modules/documents/tst_DocumentRestore.cpp ShipDocuments)
ship_add_migrations(tst_DocumentRestore)

# Document Management, step 3 Ã¢ÂÂ attachments and search
# (document-attachments-search-spec.md Ã§3).
add_ship_test(tst_DocumentAttachments
    modules/documents/tst_DocumentAttachments.cpp ShipDocuments)
ship_add_migrations(tst_DocumentAttachments)
add_ship_test(tst_DocumentSearch
    modules/documents/tst_DocumentSearch.cpp ShipDocuments)
ship_add_migrations(tst_DocumentSearch)
add_ship_test(tst_DocumentAttachmentPublishing
    modules/documents/tst_DocumentAttachmentPublishing.cpp ShipDocuments)
ship_add_migrations(tst_DocumentAttachmentPublishing)
add_ship_test(tst_DocumentAttachmentFiles
    modules/documents/tst_DocumentAttachmentFiles.cpp ShipDocuments)
ship_add_migrations(tst_DocumentAttachmentFiles)
add_ship_test(tst_DocumentAttachmentRules
    modules/documents/tst_DocumentAttachmentRules.cpp ShipDocuments)
ship_add_migrations(tst_DocumentAttachmentRules)
add_ship_test(tst_DocumentSearchIndex
    modules/documents/tst_DocumentSearchIndex.cpp ShipDocuments)
ship_add_migrations(tst_DocumentSearchIndex)
add_ship_test(tst_DocumentUnpublishedChanges
    modules/documents/tst_DocumentUnpublishedChanges.cpp ShipDocuments)
ship_add_migrations(tst_DocumentUnpublishedChanges)
add_ship_test(tst_DocumentLayout
    modules/documents/tst_DocumentLayout.cpp ShipDocuments)
ship_add_migrations(tst_DocumentLayout)
# Document Management, step 3b Ã¢ÂÂ the library (document-library-spec.md Ã§6).
add_ship_test(tst_DocumentLibraryMigration
    modules/documents/tst_DocumentLibraryMigration.cpp ShipDocuments)
ship_add_migrations(tst_DocumentLibraryMigration)

add_ship_test(tst_DocumentControlMigration
    modules/documents/tst_DocumentControlMigration.cpp ShipDocuments)
ship_add_migrations(tst_DocumentControlMigration)

add_ship_test(tst_DocumentLibraryFolders
    modules/documents/tst_DocumentLibraryFolders.cpp ShipDocuments)
ship_add_migrations(tst_DocumentLibraryFolders)

add_ship_test(tst_DocumentStandardFolders
    modules/documents/tst_DocumentStandardFolders.cpp ShipDocuments)
ship_add_migrations(tst_DocumentStandardFolders)

add_ship_test(tst_DocumentFileDocuments
    modules/documents/tst_DocumentFileDocuments.cpp ShipDocuments)
ship_add_migrations(tst_DocumentFileDocuments)

add_ship_test(tst_DocumentLibraryScreen
    modules/documents/tst_DocumentLibraryScreen.cpp ShipDocuments)
ship_add_migrations(tst_DocumentLibraryScreen)

add_ship_test(tst_DocumentDiscoverability
    modules/documents/tst_DocumentDiscoverability.cpp ShipDocuments)
ship_add_migrations(tst_DocumentDiscoverability)

# step4-followups-spec.md §5: a new Manual or Collection starts with
# something to write in.
add_ship_test(tst_DocumentFirstSection
    modules/documents/tst_DocumentFirstSection.cpp ShipDocuments)
ship_add_migrations(tst_DocumentFirstSection)

# step4-followups-spec.md §6: the attention line, which is app/'s, naming
# this module's count in this module's words â so it links both.
add_ship_test(tst_DocumentAttentionLine
    modules/documents/tst_DocumentAttentionLine.cpp ShipDocuments ShipApp)
ship_add_migrations(tst_DocumentAttentionLine)

add_ship_test(tst_DocumentEditHeader
    modules/documents/tst_DocumentEditHeader.cpp ShipDocuments)
ship_add_migrations(tst_DocumentEditHeader)

add_ship_test(tst_CertificateImportPlaceholder
    modules/certificates/tst_CertificateImportPlaceholder.cpp ShipCertificates)
ship_add_migrations(tst_CertificateImportPlaceholder)
ship_add_migrations(tst_DocumentMigrations)
ship_add_migrations(tst_DocumentSpaces)
ship_add_migrations(tst_DocumentTree)
ship_add_migrations(tst_DocumentPublishing)
ship_add_migrations(tst_DocumentImages)

# documents-editor-redesign-spec.md §9.2 and §2: the change the developer lost
# by clicking another section, and the autosave that keeps it.
add_ship_test(tst_DocumentAutosave
    modules/documents/tst_DocumentAutosave.cpp ShipDocuments)
ship_add_migrations(tst_DocumentAutosave)

# documents-editor-redesign-spec.md §4: section and heading numbers, computed
# from position and never stored.
add_ship_test(tst_DocumentNumbering
    modules/documents/tst_DocumentNumbering.cpp ShipDocuments)
ship_add_migrations(tst_DocumentNumbering)

# documents-editor-redesign-spec.md §5: the three boxes, and the evidence for
# how they are stored â the round trip the spec asked to be proved.
add_ship_test(tst_DocumentBoxes
    modules/documents/tst_DocumentBoxes.cpp ShipDocuments)
ship_add_migrations(tst_DocumentBoxes)

# documents-editor-fixes-spec.md §2.2 and §2.6 â a heading that looks like one
# while it is being written.
add_ship_test(tst_DocumentHeadingLook
    modules/documents/tst_DocumentHeadingLook.cpp ShipDocuments)
ship_add_migrations(tst_DocumentHeadingLook)

# documents-editor-redesign-spec.md §6: a picture that can be resized, aligned
# and moved, and whose size and alignment survive the page being stored.
add_ship_test(tst_DocumentPictures
    modules/documents/tst_DocumentPictures.cpp ShipDocuments)
ship_add_migrations(tst_DocumentPictures)

# documents-editor-redesign-spec.md §3: the toolbar, its shortcuts, its
# overflow and the contextual table bar.
add_ship_test(tst_DocumentToolbar
    modules/documents/tst_DocumentToolbar.cpp ShipDocuments)
ship_add_migrations(tst_DocumentToolbar)

# documents-editor-redesign-spec.md §8: the filter box, the "+ Add section"
# row, and drag and drop through the existing move code.
add_ship_test(tst_DocumentLibraryMoves
    modules/documents/tst_DocumentLibraryMoves.cpp ShipDocuments)
ship_add_migrations(tst_DocumentLibraryMoves)

# documents-editor-redesign-spec.md §9.1: Delete for a list entry nothing
# refers to, and Retire only for one that is in use.
add_ship_test(tst_LookupDelete core/tst_LookupDelete.cpp ShipWidgets)
ship_add_migrations(tst_LookupDelete)

# documents-editor-redesign-spec.md §7: the "On this page" outline, numbered
# from the page's own number and following the cursor.
add_ship_test(tst_DocumentOutline
    modules/documents/tst_DocumentOutline.cpp ShipDocuments)
ship_add_migrations(tst_DocumentOutline)

# documents-editor-fixes-spec.md §3.2 â one word for one thing, held to by a
# sweep of the UI strings.
add_ship_test(tst_DocumentWording
    modules/documents/tst_DocumentWording.cpp ShipDocuments)
ship_add_migrations(tst_DocumentWording)
target_compile_definitions(tst_DocumentWording PRIVATE
    SHIP_SRC_DIR="${CMAKE_SOURCE_DIR}/src")

# documents-editor-fixes-spec.md §3.5 â the module's two lists in Settings as
# well as behind its own â¯ menu.
add_ship_test(tst_DocumentSettingsTab
    modules/documents/tst_DocumentSettingsTab.cpp ShipDocuments ShipWidgets)
ship_add_migrations(tst_DocumentSettingsTab)

add_ship_test(tst_DocumentDraftSnapshots
    modules/documents/tst_DocumentDraftSnapshots.cpp ShipDocuments)
ship_add_migrations(tst_DocumentDraftSnapshots)

add_ship_test(tst_DocumentReference
    modules/documents/tst_DocumentReference.cpp ShipDocuments)

add_ship_test(tst_DocumentCopyReference
    modules/documents/tst_DocumentCopyReference.cpp ShipDocuments)
ship_add_migrations(tst_DocumentCopyReference)

add_ship_test(tst_DocumentReadingMode
    modules/documents/tst_DocumentReadingMode.cpp ShipDocuments)
ship_add_migrations(tst_DocumentReadingMode)

add_ship_test(tst_DocumentNewDialog
    modules/documents/tst_DocumentNewDialog.cpp ShipDocuments)

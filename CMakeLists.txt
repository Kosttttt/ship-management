# Ship Management System — top-level build description.
#
# Step 3 of the build order in CLAUDE.md §11: first-run wizard.
# Core lives in a static library so that the application and the unit tests can
# both link against exactly the same code.

cmake_minimum_required(VERSION 3.21)

project(ShipManagement
    VERSION 0.1.0
    DESCRIPTION "Modular ship management system"
    LANGUAGES CXX
)

# CLAUDE.md §2: the language is C++17, the same on every platform.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# CLAUDE.md §2: Qt 6 Widgets for the GUI, Qt SQL for SQLite.
# PrintSupport is what QPrinter lives in — needed from step 13 for the PDF
# statement (certificate-import-export-spec §8). Not a third-party dependency:
# CLAUDE.md §2 names QTextDocument + QPrinter as this project's reporting stack.
find_package(Qt6 REQUIRED COMPONENTS Widgets Sql PrintSupport)

# Turns on Qt's code generators, most importantly the meta-object compiler
# (moc). Without it, any class using Q_OBJECT fails to link.
qt_standard_project_setup()

# ---------------------------------------------------------------------------
# Migrations.
#
# Listed once, here, and attached to every target that needs them. A migration
# missing from this list is compiled into nothing and silently never runs, so
# one list is much safer than one per target.
# ---------------------------------------------------------------------------
set(SHIP_MIGRATION_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/001_create_installation.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/002_create_vessel.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/003_create_certificate.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/004_add_certificate_list_number.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/005_create_endorsement.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/006_create_app_setting.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/007_create_certificate_extension.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/008_create_certificate_attachment.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/009_add_certificate_extension_attachment_path.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/010_add_vessel_attachment_root_path.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/011_widen_certificate_list_number_check.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/012_create_document.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/013_drop_document_library.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/014_create_document_spaces.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/015_create_document_attachments.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/016_create_document_library.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/017_create_lookup_item.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/018_document_control.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/019_document_page_draft_snapshot.sql
    ${CMAKE_CURRENT_SOURCE_DIR}/migrations/020_add_survey_closing_days.sql
)

# Compiles the migrations into a target, reachable at ":/migrations/...".
# BASE strips the source directory so the resource keeps the "migrations/"
# folder name and nothing above it.
function(ship_add_migrations target)
    qt_add_resources(${target} "migrations_${target}"
        PREFIX "/"
        BASE ${CMAKE_SOURCE_DIR}
        FILES ${SHIP_MIGRATION_FILES}
    )
endfunction()

# ---------------------------------------------------------------------------
# ShipCore — infrastructure shared by the application and the tests.
# No widgets here: core must be usable without a window (CLAUDE.md §4).
# ---------------------------------------------------------------------------
qt_add_library(ShipCore STATIC
    src/core/Logger.h                 src/core/Logger.cpp
    src/core/HouseDate.h              src/core/HouseDate.cpp
    src/core/Database.h               src/core/Database.cpp
    src/core/SqlStatementSplitter.h   src/core/SqlStatementSplitter.cpp
    src/core/MigrationRunner.h        src/core/MigrationRunner.cpp
    src/core/MigrationApplier.h       src/core/MigrationApplier.cpp
    src/core/PreMigrationBackup.h     src/core/PreMigrationBackup.cpp
    src/core/BackupStatusLine.h       src/core/BackupStatusLine.cpp
    src/core/ImoNumberValidator.h     src/core/ImoNumberValidator.cpp
    src/core/InstallationContext.h    src/core/InstallationContext.cpp
    src/core/InstallationRepository.h src/core/InstallationRepository.cpp
    src/core/Vessel.h
    src/core/VesselRepository.h       src/core/VesselRepository.cpp
    src/core/VesselImoNumberCheck.h   src/core/VesselImoNumberCheck.cpp
    src/core/VesselArchiveWriter.h    src/core/VesselArchiveWriter.cpp
    src/core/LookupItem.h
    src/core/LookupItemRepository.h   src/core/LookupItemRepository.cpp
    src/core/LookupReferences.h       src/core/LookupReferences.cpp
    src/core/LookupItemOrder.h        src/core/LookupItemOrder.cpp
    src/core/LookupItemWrites.h       src/core/LookupItemWrites.cpp
    src/core/LookupListDefaults.h
    src/core/AppSetting.h
    src/core/AppSettingRepository.h   src/core/AppSettingRepository.cpp
    src/core/CsvFile.h                src/core/CsvFile.cpp
    src/core/BackupSettings.h         src/core/BackupSettings.cpp
    src/core/BackupFileInspector.h    src/core/BackupFileInspector.cpp
    src/core/DatabaseBackup.h         src/core/DatabaseBackup.cpp
    src/core/AutomaticBackup.h        src/core/AutomaticBackup.cpp
    src/core/RestoreSwap.h            src/core/RestoreSwap.cpp
    src/core/TransactionScope.h
    src/core/FileTree.h               src/core/FileTree.cpp
    src/core/ManagedFileStore.h       src/core/ManagedFileStore.cpp
    src/core/VesselAttachmentRoots.h  src/core/VesselAttachmentRoots.cpp
)

# PUBLIC: anything linking ShipCore also gets src/ as an include root, so both
# the app and the tests write #include "core/Database.h".
target_include_directories(ShipCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(ShipCore PUBLIC Qt6::Core Qt6::Sql)

# ---------------------------------------------------------------------------
# ShipWidgets — shared UI-layer pieces (step4-followups-spec.md §1).
#
# Widgets that both the shell and a module need. It links ShipCore and
# Qt6::Widgets and nothing else: no business rules and no SQL live here
# (CLAUDE.md §4), only screens.
#
# It exists because step 4 needed one — LookupListEditor is used by Settings
# and by Documents, and the only library both linked was ShipCore, which must
# stay usable without a window. A header-only widget in core/ was the
# stop-gap; this is the answer. A module linking this is not reaching into
# another module: src/widgets/ is shared ground, like core/.
# ---------------------------------------------------------------------------
qt_add_library(ShipWidgets STATIC
    src/widgets/LookupListEditor.h  src/widgets/LookupListEditor.cpp
    src/widgets/IconToolbar.h       src/widgets/IconToolbar.cpp
    src/widgets/HouseDateEdit.h     src/widgets/HouseDateEdit.cpp
    src/widgets/TableGridPicker.h   src/widgets/TableGridPicker.cpp
)

target_link_libraries(ShipWidgets PUBLIC ShipCore Qt6::Widgets)

# ---------------------------------------------------------------------------
# ShipCertificates — the Certificate Control module.
#
# Its own library, mirroring the folder split in CLAUDE.md §8. It depends on
# ShipCore and on app/IModule.h, and nothing depends on it except the registry
# — which is what "adding a module requires zero changes to existing modules"
# has to mean in build terms.
# ---------------------------------------------------------------------------
qt_add_library(ShipCertificates STATIC
    src/modules/certificates/CertificatesModule.h
    src/modules/certificates/CertificatesModule.cpp
    src/modules/certificates/CertificateAlertProvider.h
    src/modules/certificates/CertificateAlertProvider.cpp
    src/modules/certificates/domain/Certificate.h
    src/modules/certificates/domain/Certificate.cpp
    src/modules/certificates/domain/Endorsement.h
    src/modules/certificates/domain/Endorsement.cpp
    src/modules/certificates/domain/CertificateAttachment.h
    src/modules/certificates/domain/AttachmentNaming.h
    src/modules/certificates/domain/AttachmentNaming.cpp
    src/modules/certificates/domain/CertificateExtension.h
    src/modules/certificates/domain/CertificateAttention.h
    src/modules/certificates/domain/CertificateAttention.cpp
    src/modules/certificates/domain/CertificateState.h
    src/modules/certificates/domain/CertificateState.cpp
    src/modules/certificates/domain/CertificateValidation.h
    src/modules/certificates/domain/CertificateValidation.cpp
    src/modules/certificates/domain/SurveySchedule.h
    src/modules/certificates/domain/SurveySchedule.cpp
    src/modules/certificates/data/CertificateRepository.h
    src/modules/certificates/data/CertificateRepository.cpp
    src/modules/certificates/data/EndorsementRepository.h
    src/modules/certificates/data/EndorsementRepository.cpp
    src/modules/certificates/data/CertificateExtensionRepository.h
    src/modules/certificates/data/CertificateExtensionRepository.cpp
    src/modules/certificates/data/CertificateAttachmentRepository.h
    src/modules/certificates/data/CertificateAttachmentRepository.cpp
    src/modules/certificates/data/CertificateAttachmentStorage.h
    src/modules/certificates/data/CertificateAttachmentStorage.cpp
    src/modules/certificates/service/CertificateIssueDatePlaceholder.h
    src/modules/certificates/service/CertificateIssueDatePlaceholder.cpp
    src/modules/certificates/service/CertificateCsvValues.h
    src/modules/certificates/service/CertificateCsvValues.cpp
    src/modules/certificates/service/CertificateCsvFormat.h
    src/modules/certificates/service/CertificateCsvFormat.cpp
    src/modules/certificates/service/CertificateCsvFileChecks.h
    src/modules/certificates/service/CertificateCsvFileChecks.cpp
    src/modules/certificates/service/CertificateCsvExporter.h
    src/modules/certificates/service/CertificateCsvExporter.cpp
    src/modules/certificates/service/CertificateCsvImporter.h
    src/modules/certificates/service/CertificateCsvImporter.cpp
    src/modules/certificates/service/CertificateReportBuilder.h
    src/modules/certificates/service/CertificateReportBuilder.cpp
    src/modules/certificates/service/CertificateListCriteria.h
    src/modules/certificates/service/CertificateListRows.h
    src/modules/certificates/service/CertificateListRows.cpp
    src/modules/certificates/service/CertificateSearch.h
    src/modules/certificates/service/CertificateSearch.cpp
    src/modules/certificates/service/CertificateBulkDeletion.h
    src/modules/certificates/service/CertificateBulkDeletion.cpp
    src/modules/certificates/service/CertificateAttachmentService.h
    src/modules/certificates/service/CertificateAttachmentService.cpp
    src/modules/certificates/service/CertificateDeletionService.h
    src/modules/certificates/service/CertificateDeletionService.cpp
    src/modules/certificates/ui/CertificateEditForm.h
    src/modules/certificates/ui/CertificateEditForm.cpp
    src/modules/certificates/ui/CertificateEditDialog.h
    src/modules/certificates/ui/CertificateEditDialog.cpp
    src/modules/certificates/ui/CertificateListWidget.h
    src/modules/certificates/ui/CertificateListWidget.cpp
    src/modules/certificates/ui/CertificateListRow.h
    src/modules/certificates/ui/BlankSorting.h
    src/modules/certificates/ui/BlankSorting.cpp
    src/modules/certificates/ui/NumberItem.h
    src/modules/certificates/ui/NumberItem.cpp
    src/modules/certificates/ui/CertificateListFilterBar.h
    src/modules/certificates/ui/CertificateListFilterBar.cpp
    src/modules/certificates/ui/CertificateListTableArea.h
    src/modules/certificates/ui/CertificateListTableArea.cpp
    src/modules/certificates/ui/CertificateRowRenderer.h  src/modules/certificates/ui/CertificateRowRenderer.cpp
    src/modules/certificates/ui/CertificateCategoryTabs.h src/modules/certificates/ui/CertificateCategoryTabs.cpp
    src/modules/certificates/ui/CertificateIoActions.h
    src/modules/certificates/ui/CertificateIoActions.cpp
    src/modules/certificates/ui/CertificateImportPreviewDialog.h
    src/modules/certificates/ui/CertificateImportPreviewDialog.cpp
    src/modules/certificates/ui/CertificateListActions.h
    src/modules/certificates/ui/CertificateListActions.cpp
    src/modules/certificates/ui/CertificateSelection.h
    src/modules/certificates/ui/CertificateSelection.cpp
    src/modules/certificates/ui/CertificateDeleteActions.h
    src/modules/certificates/ui/CertificateDeleteActions.cpp
    src/modules/certificates/ui/CertificateAttachmentActions.h
    src/modules/certificates/ui/CertificateAttachmentActions.cpp
    src/modules/certificates/ui/ListNumberItem.h
    src/modules/certificates/ui/ListNumberItem.cpp
    src/modules/certificates/ui/DateItem.h
    src/modules/certificates/ui/DateItem.cpp
    src/modules/certificates/ui/TableHeaderSettings.h
    src/modules/certificates/ui/TableHeaderSettings.cpp
    src/modules/certificates/ui/StatusItem.h
    src/modules/certificates/ui/StatusItem.cpp
    src/modules/certificates/ui/EndorsementEditForm.h
    src/modules/certificates/ui/EndorsementEditForm.cpp
    src/modules/certificates/ui/EndorsementEditDialog.h
    src/modules/certificates/ui/EndorsementEditDialog.cpp
    src/modules/certificates/ui/EndorsementSection.h
    src/modules/certificates/ui/EndorsementSection.cpp
    src/modules/certificates/ui/CertificateExtensionDialog.h
    src/modules/certificates/ui/CertificateExtensionDialog.cpp
    src/modules/certificates/ui/AttachmentChooser.h
    src/modules/certificates/ui/AttachmentChooser.cpp
    src/modules/certificates/ui/AttachmentSourceField.h
    src/modules/certificates/ui/AttachmentSourceField.cpp
)

target_link_libraries(ShipCertificates PUBLIC ShipCore ShipWidgets Qt6::Widgets Qt6::PrintSupport)

# ---------------------------------------------------------------------------
# ShipDocuments — the Document Management module.
#
# Its own library, like ShipCertificates and for the same reason. It links
# ShipCore and nothing else: a module may never reach into another module's
# folders (CLAUDE.md §5), and the build says so rather than trusting everyone
# to remember. An #include of anything under modules/certificates/ from here
# fails to compile, which is the point.
# ---------------------------------------------------------------------------
qt_add_library(ShipDocuments STATIC
    src/modules/documents/DocumentsModule.h
    src/modules/documents/DocumentsModule.cpp
    src/modules/documents/DocumentReviewAlertProvider.h
    src/modules/documents/DocumentReviewAlertProvider.cpp
    src/modules/documents/domain/DocumentSpace.h
    src/modules/documents/domain/DocumentSpace.cpp
    src/modules/documents/domain/DocumentNumbering.h
    src/modules/documents/domain/DocumentNumbering.cpp
    src/modules/documents/domain/DocumentWords.h
    src/modules/documents/domain/DocumentWords.cpp
    src/modules/documents/domain/DocumentFolder.h
    src/modules/documents/domain/DocumentFileVersion.h
    src/modules/documents/domain/DocumentReference.h
    src/modules/documents/domain/DocumentReference.cpp
    src/modules/documents/domain/DocumentDraftSnapshot.h
    src/modules/documents/domain/DocumentDraftSnapshot.cpp
    src/modules/documents/domain/DocumentPage.h
    src/modules/documents/domain/DocumentBlocks.h
    src/modules/documents/domain/DocumentBlocks.cpp
    src/modules/documents/domain/DocumentDiff.h
    src/modules/documents/domain/DocumentDiff.cpp
    src/modules/documents/domain/DocumentAttachment.h
    src/modules/documents/domain/DocumentAttachment.cpp
    src/modules/documents/domain/DocumentControl.h
    src/modules/documents/domain/DocumentControl.cpp
    src/modules/documents/domain/DocumentRevisionLine.h
    src/modules/documents/domain/DocumentRevisionLine.cpp
    src/modules/documents/data/DocumentSql.h
    src/modules/documents/data/DocumentSpaceRepository.h
    src/modules/documents/data/DocumentSpaceRepository.cpp
    src/modules/documents/data/DocumentSpaceWrites.h
    src/modules/documents/data/DocumentSpaceWrites.cpp
    src/modules/documents/data/DocumentLibraryScope.h
    src/modules/documents/data/DocumentLibraryScope.cpp
    src/modules/documents/data/DocumentFolderRepository.h
    src/modules/documents/data/DocumentFolderRepository.cpp
    src/modules/documents/data/DocumentFolderMoves.h
    src/modules/documents/data/DocumentFolderMoves.cpp
    src/modules/documents/data/DocumentFolderRemovals.h
    src/modules/documents/data/DocumentFolderRemovals.cpp
    src/modules/documents/data/DocumentStandardFolders.h
    src/modules/documents/data/DocumentStandardFolders.cpp
    src/modules/documents/data/DocumentStandardFolderApplier.h
    src/modules/documents/data/DocumentStandardFolderApplier.cpp
    src/modules/documents/data/DocumentFileVersions.h
    src/modules/documents/data/DocumentFileVersions.cpp
    src/modules/documents/data/DocumentDraftSnapshotRepository.h
    src/modules/documents/data/DocumentDraftSnapshotRepository.cpp
    src/modules/documents/data/DocumentPageRepository.h
    src/modules/documents/data/DocumentPageRepository.cpp
    src/modules/documents/data/DocumentPageMoves.h
    src/modules/documents/data/DocumentPageMoves.cpp
    src/modules/documents/data/DocumentPageRemovals.h
    src/modules/documents/data/DocumentPageRemovals.cpp
    src/modules/documents/data/DocumentRevisionRows.h
    src/modules/documents/data/DocumentRevisionRows.cpp
    src/modules/documents/data/DocumentRevisionStore.h
    src/modules/documents/data/DocumentRevisionStore.cpp
    src/modules/documents/data/DocumentRevisionNumbering.h
    src/modules/documents/data/DocumentRevisionNumbering.cpp
    src/modules/documents/data/DocumentHistoryReader.h
    src/modules/documents/data/DocumentHistoryReader.cpp
    src/modules/documents/data/DocumentAttachmentVersions.h
    src/modules/documents/data/DocumentAttachmentVersions.cpp
    src/modules/documents/data/DocumentAttachmentSets.h
    src/modules/documents/data/DocumentAttachmentSets.cpp
    src/modules/documents/data/DocumentAttachmentRepository.h
    src/modules/documents/data/DocumentAttachmentRepository.cpp
    src/modules/documents/data/DocumentAttachmentRemovals.h
    src/modules/documents/data/DocumentAttachmentRemovals.cpp
    src/modules/documents/data/DocumentSearchIndex.h
    src/modules/documents/data/DocumentSearchIndex.cpp
    src/modules/documents/data/DocumentSearchQuery.h
    src/modules/documents/data/DocumentSearchQuery.cpp
    src/modules/documents/data/DocumentSearchTerms.h
    src/modules/documents/data/DocumentSearchTerms.cpp
    src/modules/documents/data/DocumentNumberSearch.h
    src/modules/documents/data/DocumentNumberSearch.cpp
    src/modules/documents/data/DocumentImageStore.h
    src/modules/documents/data/DocumentImageStore.cpp
    src/modules/documents/data/DocumentAppliesTo.h
    src/modules/documents/data/DocumentAppliesTo.cpp
    src/modules/documents/data/DocumentReviews.h
    src/modules/documents/data/DocumentReviews.cpp
    src/modules/documents/data/DocumentControlWrites.h
    src/modules/documents/data/DocumentControlWrites.cpp
    src/modules/documents/data/DocumentRegisterReader.h
    src/modules/documents/data/DocumentRegisterReader.cpp
    src/modules/documents/service/DocumentCreation.h
    src/modules/documents/service/DocumentCreation.cpp
    src/modules/documents/service/DocumentDraftSnapshots.h
    src/modules/documents/service/DocumentDraftSnapshots.cpp
    src/modules/documents/service/DocumentAutosave.h
    src/modules/documents/service/DocumentAutosave.cpp
    src/modules/documents/service/DocumentFilePublisher.h
    src/modules/documents/service/DocumentFilePublisher.cpp
    src/modules/documents/service/DocumentPublisher.h
    src/modules/documents/service/DocumentPublisher.cpp
    src/modules/documents/service/DocumentRestorer.h
    src/modules/documents/service/DocumentRestorer.cpp
    src/modules/documents/service/DocumentRevisionWriter.h
    src/modules/documents/service/DocumentRevisionWriter.cpp
    src/modules/documents/service/DocumentPageStatus.h
    src/modules/documents/service/DocumentPageStatus.cpp
    src/modules/documents/service/DocumentAttachmentFiles.h
    src/modules/documents/service/DocumentAttachmentFiles.cpp
    src/modules/documents/ui/WordPasteCleaner.h
    src/modules/documents/ui/WordPasteCleaner.cpp
    src/modules/documents/ui/DocumentRichEdit.h
    src/modules/documents/ui/DocumentRichEdit.cpp
    src/modules/documents/ui/StoredImageDocument.h
    src/modules/documents/ui/StoredImageDocument.cpp
    src/modules/documents/ui/DocumentImagePaste.h
    src/modules/documents/ui/DocumentImagePaste.cpp
    src/modules/documents/ui/DocumentHeadingNumbers.h
    src/modules/documents/ui/DocumentHeadingNumbers.cpp
    src/modules/documents/ui/DocumentEditorToolbar.h
    src/modules/documents/ui/DocumentEditorToolbar.cpp
    src/modules/documents/ui/DocumentInsertActions.h
    src/modules/documents/ui/DocumentInsertActions.cpp
    src/modules/documents/ui/DocumentPublishDialog.h
    src/modules/documents/ui/DocumentPublishDialog.cpp
    src/modules/documents/ui/DocumentRevisionLineFields.h
    src/modules/documents/ui/DocumentRevisionLineFields.cpp
    src/modules/documents/ui/DocumentListsDialog.h
    src/modules/documents/ui/DocumentListsDialog.cpp
    src/modules/documents/ui/DocumentListsPanel.h
    src/modules/documents/ui/DocumentListsPanel.cpp
    src/modules/documents/ui/DocumentPropertiesDialog.h
    src/modules/documents/ui/DocumentPropertiesDialog.cpp
    src/modules/documents/ui/DocumentReviewDialog.h
    src/modules/documents/ui/DocumentReviewDialog.cpp
    src/modules/documents/ui/DocumentControlActions.h
    src/modules/documents/ui/DocumentControlActions.cpp
    src/modules/documents/ui/DocumentRegisterModel.h
    src/modules/documents/ui/DocumentRegisterModel.cpp
    src/modules/documents/ui/DocumentRegisterFilter.h
    src/modules/documents/ui/DocumentRegisterFilter.cpp
    src/modules/documents/ui/DocumentRegisterView.h
    src/modules/documents/ui/DocumentRegisterView.cpp
    src/modules/documents/ui/DocumentRegisterActions.h
    src/modules/documents/ui/DocumentRegisterActions.cpp
    src/modules/documents/ui/DocumentControlWiring.h
    src/modules/documents/ui/DocumentControlWiring.cpp
    src/modules/documents/ui/DocumentPageWiring.h
    src/modules/documents/ui/DocumentPageWiring.cpp
    src/modules/documents/ui/DocumentFileWiring.h
    src/modules/documents/ui/DocumentFileWiring.cpp
    src/modules/documents/ui/DocumentAttachmentWiring.h
    src/modules/documents/ui/DocumentAttachmentWiring.cpp
    src/modules/documents/ui/DocumentControlToolbarItems.h
    src/modules/documents/ui/DocumentControlToolbarItems.cpp
    src/modules/documents/ui/DocumentRevisionLines.h
    src/modules/documents/ui/DocumentRevisionLines.cpp
    src/modules/documents/ui/DocumentHistoryComparisons.h
    src/modules/documents/ui/DocumentHistoryComparisons.cpp
    src/modules/documents/ui/DocumentDiffMarks.h
    src/modules/documents/ui/DocumentDiffMarks.cpp
    src/modules/documents/ui/DocumentDiffRenderer.h
    src/modules/documents/ui/DocumentDiffRenderer.cpp
    src/modules/documents/ui/DocumentNewDialog.h
    src/modules/documents/ui/DocumentNewDialog.cpp
    src/modules/documents/ui/DocumentReadingMode.h
    src/modules/documents/ui/DocumentReadingMode.cpp
    src/modules/documents/ui/DocumentReferenceCopier.h
    src/modules/documents/ui/DocumentReferenceCopier.cpp
    src/modules/documents/ui/DocumentRevisionRows.h
    src/modules/documents/ui/DocumentRevisionRows.cpp
    src/modules/documents/ui/DocumentRevisionDialog.h
    src/modules/documents/ui/DocumentRevisionDialog.cpp
    src/modules/documents/ui/DocumentDraftHistoryPanel.h
    src/modules/documents/ui/DocumentDraftHistoryPanel.cpp
    src/modules/documents/ui/DocumentHistoryDialog.h
    src/modules/documents/ui/DocumentHistoryDialog.cpp
    src/modules/documents/ui/DocumentRevisionsDialog.h
    src/modules/documents/ui/DocumentRevisionsDialog.cpp
    src/modules/documents/ui/DocumentHistoryActions.h
    src/modules/documents/ui/DocumentHistoryActions.cpp
    src/modules/documents/ui/DocumentPageActions.h
    src/modules/documents/ui/DocumentPageActions.cpp
    src/modules/documents/ui/DocumentAttachmentPanel.h
    src/modules/documents/ui/DocumentAttachmentPanel.cpp
    src/modules/documents/ui/DocumentAttachmentRow.h
    src/modules/documents/ui/DocumentAttachmentRow.cpp
    src/modules/documents/ui/DocumentAttachmentActions.h
    src/modules/documents/ui/DocumentAttachmentActions.cpp
    src/modules/documents/ui/DocumentVersionsDialog.h
    src/modules/documents/ui/DocumentVersionsDialog.cpp
    src/modules/documents/ui/DocumentSearchPanel.h
    src/modules/documents/ui/DocumentSearchPanel.cpp
    src/modules/documents/ui/DocumentSearchNavigation.h
    src/modules/documents/ui/DocumentSearchNavigation.cpp
    src/modules/documents/ui/DocumentPageEditor.h
    src/modules/documents/ui/DocumentPageEditor.cpp
    src/modules/documents/ui/DocumentBoxes.h
    src/modules/documents/ui/DocumentBoxes.cpp
    src/modules/documents/ui/DocumentEditorIcons.h
    src/modules/documents/ui/DocumentEditorIcons.cpp
    src/modules/documents/ui/DocumentParagraphStyles.h
    src/modules/documents/ui/DocumentParagraphStyles.cpp
    src/modules/documents/ui/DocumentTableTools.h
    src/modules/documents/ui/DocumentTableTools.cpp
    src/modules/documents/ui/DocumentPictureDrag.h
    src/modules/documents/ui/DocumentPictureDrag.cpp
    src/modules/documents/ui/DocumentPictureTools.h
    src/modules/documents/ui/DocumentPictureTools.cpp
    src/modules/documents/ui/DocumentPictureActions.h
    src/modules/documents/ui/DocumentPictureActions.cpp
    src/modules/documents/ui/DocumentPageOutline.h
    src/modules/documents/ui/DocumentPageOutline.cpp
    src/modules/documents/ui/DocumentSideColumn.h
    src/modules/documents/ui/DocumentSideColumn.cpp
    src/modules/documents/ui/DocumentLibraryFilterBox.h
    src/modules/documents/ui/DocumentLibraryFilterBox.cpp
    src/modules/documents/ui/DocumentLibraryTreeFilter.h
    src/modules/documents/ui/DocumentLibraryTreeFilter.cpp
    src/modules/documents/ui/DocumentLibraryDropTree.h
    src/modules/documents/ui/DocumentLibraryDropTree.cpp
    src/modules/documents/ui/DocumentLibraryDrops.h
    src/modules/documents/ui/DocumentLibraryDrops.cpp
    src/modules/documents/ui/DocumentPageHeader.h
    src/modules/documents/ui/DocumentPageHeader.cpp
    src/modules/documents/ui/DocumentPageToolbar.h
    src/modules/documents/ui/DocumentPageToolbar.cpp
    src/modules/documents/ui/DocumentTrailLabel.h
    src/modules/documents/ui/DocumentTrailLabel.cpp
    src/modules/documents/ui/DocumentPageStack.h
    src/modules/documents/ui/DocumentPageStack.cpp
    src/modules/documents/ui/DocumentPageView.h
    src/modules/documents/ui/DocumentPageView.cpp
    src/modules/documents/ui/DocumentPageSaveGuard.h
    src/modules/documents/ui/DocumentPageSaveGuard.cpp
    src/modules/documents/ui/DocumentTreeActions.h
    src/modules/documents/ui/DocumentTreeActions.cpp
    src/modules/documents/ui/DocumentTreeMenu.h
    src/modules/documents/ui/DocumentTreeMenu.cpp
    src/modules/documents/ui/DocumentTreeRow.h
    src/modules/documents/ui/DocumentTreeRow.cpp
    src/modules/documents/ui/DocumentWidgetState.h
    src/modules/documents/ui/DocumentWidgetState.cpp
    src/modules/documents/ui/DocumentLibraryNode.h
    src/modules/documents/ui/DocumentLibrarySelector.h
    src/modules/documents/ui/DocumentLibrarySelector.cpp
    src/modules/documents/ui/DocumentLibraryMenu.h
    src/modules/documents/ui/DocumentLibraryMenu.cpp
    src/modules/documents/ui/DocumentMoveTargetDialog.h
    src/modules/documents/ui/DocumentMoveTargetDialog.cpp
    src/modules/documents/ui/DocumentStandardFoldersDialog.h
    src/modules/documents/ui/DocumentStandardFoldersDialog.cpp
    src/modules/documents/ui/DocumentLibraryActions.h
    src/modules/documents/ui/DocumentLibraryActions.cpp
    src/modules/documents/ui/DocumentLibraryTrail.h
    src/modules/documents/ui/DocumentLibraryTrail.cpp
    src/modules/documents/ui/DocumentLibraryReader.h
    src/modules/documents/ui/DocumentLibraryReader.cpp
    src/modules/documents/ui/DocumentLibraryContents.h
    src/modules/documents/ui/DocumentLibraryContents.cpp
    src/modules/documents/ui/DocumentLibrarySelection.h
    src/modules/documents/ui/DocumentLibrarySelection.cpp
    src/modules/documents/ui/DocumentLibraryTreeBuilder.h
    src/modules/documents/ui/DocumentLibraryTreeBuilder.cpp
    src/modules/documents/ui/DocumentLibraryTreeActions.h
    src/modules/documents/ui/DocumentLibraryTreeActions.cpp
    src/modules/documents/ui/DocumentLibraryTreeMenus.h
    src/modules/documents/ui/DocumentLibraryTreeMenus.cpp
    src/modules/documents/ui/DocumentLibraryTree.h
    src/modules/documents/ui/DocumentLibraryTree.cpp
    src/modules/documents/ui/DocumentLibraryPanel.h
    src/modules/documents/ui/DocumentLibraryPanel.cpp
    src/modules/documents/ui/DocumentLibraryToolbar.h
    src/modules/documents/ui/DocumentLibraryToolbar.cpp
    src/modules/documents/ui/DocumentLibraryTargets.h
    src/modules/documents/ui/DocumentLibraryTargets.cpp
    src/modules/documents/ui/DocumentKindIcons.h
    src/modules/documents/ui/DocumentKindIcons.cpp
    src/modules/documents/ui/DocumentOverviewView.h
    src/modules/documents/ui/DocumentOverviewView.cpp
    src/modules/documents/ui/DocumentColumnLayout.h
    src/modules/documents/ui/DocumentColumnLayout.cpp
    src/modules/documents/ui/DocumentFileView.h
    src/modules/documents/ui/DocumentFileView.cpp
    src/modules/documents/ui/DocumentFileActions.h
    src/modules/documents/ui/DocumentFileActions.cpp
    src/modules/documents/ui/DocumentFileHistoryDialog.h
    src/modules/documents/ui/DocumentFileHistoryDialog.cpp
    src/modules/documents/ui/DocumentDetailView.h
    src/modules/documents/ui/DocumentDetailView.cpp
    src/modules/documents/ui/DocumentDetailPresenter.h
    src/modules/documents/ui/DocumentDetailPresenter.cpp
    src/modules/documents/ui/DocumentsWidget.h
    src/modules/documents/ui/DocumentsWidget.cpp
)

target_link_libraries(ShipDocuments PUBLIC ShipCore ShipWidgets Qt6::Widgets)

# ---------------------------------------------------------------------------
# ShipApp — the shell: MainWindow, the module registry, the wizard, vessels.
#
# A library rather than sources compiled straight into the executable, so the
# widget tests can link the very same code the application runs.
# ---------------------------------------------------------------------------
qt_add_library(ShipApp STATIC
    src/app/IModule.h
    src/app/Migration.h
    src/app/AlertProvider.h
    src/app/AlertBanner.h            src/app/AlertBanner.cpp
    src/app/AttentionCounts.h        src/app/AttentionCounts.cpp
    src/app/AttentionNavigation.h    src/app/AttentionNavigation.cpp
    src/app/AttentionLine.h          src/app/AttentionLine.cpp
    src/app/VesselSelectorBar.h      src/app/VesselSelectorBar.cpp
    src/app/ModuleRegistry.h        src/app/ModuleRegistry.cpp
    src/app/MainWindow.h           src/app/MainWindow.cpp
    src/app/DataDirectoryOption.h  src/app/DataDirectoryOption.cpp
    src/app/FirstRunWizard.h       src/app/FirstRunWizard.cpp
    src/app/InstallationModePage.h src/app/InstallationModePage.cpp
    src/app/VesselIdentityPage.h   src/app/VesselIdentityPage.cpp
    src/app/ImoNumberMessages.h    src/app/ImoNumberMessages.cpp
    src/app/VesselEditForm.h       src/app/VesselEditForm.cpp
    src/app/VesselEditDialog.h     src/app/VesselEditDialog.cpp
    src/app/VesselListWidget.h     src/app/VesselListWidget.cpp
    src/app/VesselArchiveActions.h src/app/VesselArchiveActions.cpp
    src/app/DatabaseBackupSettings.h src/app/DatabaseBackupSettings.cpp
    src/app/RestoreConfirmationDialog.h src/app/RestoreConfirmationDialog.cpp
    src/app/RestoreFromBackup.h src/app/RestoreFromBackup.cpp
    src/app/VesselDetailPage.h     src/app/VesselDetailPage.cpp
    src/app/SettingsPage.h         src/app/SettingsPage.cpp
    src/app/AlertThresholdSettings.h src/app/AlertThresholdSettings.cpp
    src/app/VesselTypeSettings.h   src/app/VesselTypeSettings.cpp
    src/app/StartupNoticeBar.h     src/app/StartupNoticeBar.cpp
    src/app/AttachmentFolderSettings.h src/app/AttachmentFolderSettings.cpp
)

target_link_libraries(ShipApp PUBLIC ShipCore ShipWidgets ShipCertificates ShipDocuments Qt6::Widgets)

# ---------------------------------------------------------------------------
# The application.
# ---------------------------------------------------------------------------
qt_add_executable(ShipManagement src/main.cpp)

target_link_libraries(ShipManagement PRIVATE ShipApp)
ship_add_migrations(ShipManagement)

# The console window shows diagnostic output in a Debug build. A Release
# build hides it automatically — gated by config so nobody has to remember
# to flip this by hand before shipping.
set_target_properties(ShipManagement PROPERTIES
    WIN32_EXECUTABLE $<CONFIG:Release>
    MACOSX_BUNDLE    $<CONFIG:Release>
)

# ---------------------------------------------------------------------------
# Tests.
# ---------------------------------------------------------------------------
enable_testing()
add_subdirectory(tests)

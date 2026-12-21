# Test coverage mapping: inherited tests/bot to the independent Bot API 10.5 layer

Status: WRITTEN, NOT COMPILED, NOT RUN. Every PORTED test below exists in source form only.

Legend
- PORTED: a new test in this pass covers the same behaviour. File: tests/botapi105/ported_coverage_test.cpp or webhook_loopback_test.cpp.
- COVERED: an existing botapi105 test already covers the behaviour (named).
- PARTIAL: an existing test covers part of the behaviour. The gap is named.
- CHANGED: the new layer deliberately behaves differently. The difference is in BOT_API_10_5_COMPATIBILITY_REGRESSION.md.
- N/A: the mechanism does not exist in the new layer. The reason is given.
- OPEN: not covered. Recorded in VALIDATION_PENDING.md as a follow-up.

Totals: 110 inherited test cases in 10 files.

## Api.cpp (24)

| Inherited test | Status | New location or reason |
|---|---|---|
| GeneratedMethodMapsTelegramErrors | COVERED | client_test ApiErrorCarriesRetryAfter (ApiError from error_code) |
| GeneratedMethodPreservesTelegramErrorParameters | COVERED | client_test ApiErrorCarriesRetryAfter (retry_after, migrate_to_chat_id) |
| PassesCompleteUrlToHttpClient | PORTED | ported_coverage Client.ComposesMethodUrlFromApiBaseAndToken |
| DownloadFilePassesCompleteUrlAndFieldsToHttpClient | PORTED | ported_coverage Client.DownloadComposesFileUrl |
| GetChatAdministratorsPreservesAdministratorRights | OPEN | needs a ChatMember union fixture (see codec union items) |
| SerializesRequiredVariantArgumentsAndOmitsEmptyOptionalArguments | COVERED | codec_test OptionalFieldsAreOmittedWhenAbsent |
| SerializesStringVariantAndPresentOptionalArguments | OPEN | variant chat_id write path; add codec fixture |
| SerializesOptionalFileIdStoredInsideVariant | OPEN | InputFile variant with file_id; add codec fixture |
| SerializesArgumentObject | N/A | the inherited argument-object API is replaced by typed parameter structs; omission covered by codec_test |
| ArgumentObjectPreservesAdjacentBooleanParameterOrder | N/A | positional parameters no longer exist; fields are named |
| ArgumentObjectPreservesLegacyDefaults | N/A | legacy defaults are not carried over (C-2) |
| SerializesWebhookFileAndStructuredArguments | OPEN | setWebhook certificate upload; needs a fixture |
| SendMediaGroupUploadsNamedAttachments | COVERED | client_test MultipartIsUsedWhenFilesAreAttached |
| EditMessageMediaUploadsNamedAttachment | COVERED | client_test MultipartIsUsedWhenFilesAreAttached (same mechanism) |
| EditEphemeralMessageMediaUploadsNamedAttachment | OPEN | ephemeral_message_parameters write path |
| SendRichMessageSerializesNestedMediaAndUploadsNamedAttachment | OPEN | RichText plus attachment; codec_test covers RichText parse only |
| RejectsInvalidNamedAttachments | OPEN | Client::call does not validate upload names yet; decision needed |
| SerializesFileStoredInsideVariant | OPEN | as SerializesOptionalFileIdStoredInsideVariant |
| SerializesStreamingFilePathInsideVariant | N/A | streaming from disk removed; InputFile::from_upload holds bytes in memory (documented limit) |
| LeavesDocumentedWebhookDefaultToTelegram | COVERED | codec_test OptionalFieldsAreOmittedWhenAbsent |
| PreservesLegacyParameterOrder | N/A | C-2 |
| MapsLegacyEphemeralArgumentsToBotApi10_3Parameters | N/A | C-2 |
| PreservesLegacyDefaults | N/A | C-2 |
| MapsInlineTrueResultToNullLegacyMessage | OPEN | the new layer returns the spec type "Message or True" through RETURN_OVERRIDES; add a test for editMessage returning True |

## CurlHttpClient.cpp (6)

| Inherited test | Status | New location or reason |
|---|---|---|
| CancelWithoutMethodThrowsRequestCancelled | COVERED | client_test CancelledClientMakesNoRequest |
| CancelWithMethodThrowsRequestCancelledWithMethodName | CHANGED | CancelledError does not carry the method name; the URL and token are never put in messages (C-2 note) |
| EternalCancellationIsObservable | OPEN | live libcurl progress callback; WSL validation |
| SendsBinaryMultipartFileWithMetadata | OPEN | libcurl multipart on the wire; WSL validation against a local server |
| StreamsMultipartFileFromDisk | N/A | streaming removed (see SerializesStreamingFilePathInsideVariant) |
| SupportsConcurrentMultipartRequests | OPEN | concurrency under ThreadSanitizer; WSL section 8 |

## EventHandler.cpp (8)

| Inherited test | Status | New location or reason |
|---|---|---|
| KnownCommandNotifiesAnyAndMatchingCommandListeners | COVERED | dispatch_test RoutesCommandCaseInsensitively; a handled command skips message handlers |
| CommandWithoutArgumentsIgnoresBotUsername | PARTIAL | dispatch_test AcceptsOwnUsernameAndRejectsOtherBots; the no-argument case is not asserted |
| UnknownCommandNotifiesUnknownCommandListener | CHANGED | there is no unknown-command listener; an unknown command reaches on_message (dispatch_test FallsBackToMessageHandler) |
| PlainTextNotifiesNonCommandListener | COVERED | dispatch_test FallsBackToMessageHandlerWhenNoCommandMatches |
| RemovedCommandListenerIsNotCalled | N/A | handlers cannot be removed (C-4) |
| CommandListCanBeRegisteredAndRemoved | N/A | handlers cannot be removed (C-4) |
| DispatchesEverySupportedUpdateType | PARTIAL | routing_test covers inline, chosen result, poll answer, shipping, pre-checkout, membership, join request; the other kinds are OPEN |
| SuccessfulPaymentNotifiesListener | OPEN | successful_payment is a Message field; needs a fixture with the required SuccessfulPayment fields |

## HttpFormField.cpp (4)

| Inherited test | Status | New location or reason |
|---|---|---|
| StoresTextValue | N/A | the form-field type is removed; multipart parts are built in Client::call (client_test MultipartIsUsedWhenFilesAreAttached) |
| StoresFileValue | N/A | as StoresTextValue; upload wire form covered by codec_test InputFileUploadWritesAttachReference |
| InputFile.CreatesFromBinaryDataInMemory | PARTIAL | ported_coverage InputFile.FromIdKeepsIdentifier; the upload form is covered by codec_test InputFileUploadWritesAttachReference |
| InputFile.CreatesStreamingFileWithoutReadingContents | N/A | streaming removed |

## HttpServer.cpp (4)

| Inherited test | Status | New location or reason |
|---|---|---|
| ClosesConnectionAndAcceptsNextClient | PORTED | webhook_loopback_test SequentialRequestsEachGetAResponse |
| AcceptsAnotherClientWhileFirstRequestIsIncomplete | PORTED | webhook_loopback_test SecondClientIsServedWhileFirstRequestIsIncomplete |
| ReportsRequestHandlerErrors | CHANGED | webhook_loopback_test HandlerErrorIsReportedAndStillAcknowledged (error goes to on_error, reply is 200) |
| SignalStopsServer | N/A | signal handling belongs to the caller; the example installs handlers and calls stop() |

## InlineKeyboard.cpp (18)

| Inherited test | Status | New location or reason |
|---|---|---|
| MarkupSerializesRowsAndOmitsUnsetForceReply | PARTIAL | codec_test OptionalFieldsAreOmittedWhenAbsent; row serialisation not asserted |
| MarkupPreservesForceReplyRoundTrip | OPEN | ReplyMarkup union round trip; add fixture |
| MarkupRequiresInlineKeyboardField | PARTIAL | codec_test MissingRequiredFieldThrows (structural) |
| EmptyKeyboardRoundTripsAsEmptyArray | PORTED | ported_coverage Codec.EmptyKeyboardEncodesAsEmptyArray |
| EditMessageReplyMarkupRemovalSendsEmptyKeyboard | OPEN | method body check; needs transport fixture per method |
| EditMessageReplyMarkupSendsKeyboard | OPEN | as above |
| EditMessageTextSendsKeyboardOrOmitsIt | OPEN | as above |
| EditMessageCaptionSendsKeyboardOrOmitsIt | OPEN | as above |
| EditMessageMediaSendsKeyboard | OPEN | as above |
| AnswerCallbackQueryBodyOmitsDefaults | OPEN | params encoding; add codec fixture |
| AnswerCallbackQuerySendsAlertTextAndCacheTime | OPEN | as above |
| CallbackQueryParsesInaccessibleMessage | COVERED | codec_test InaccessibleMessageIsSelectedByDateZero |
| CallbackQueryParsesAccessibleMessage | COVERED | codec_test RegularMessageIsSelectedByNonZeroDate |
| CallbackQueryRequiresIdFromAndChatInstance | PORTED | ported_coverage Codec.CallbackQueryRequiresIdAndChatInstance |
| CallbackQueryReachesEveryListenerInOrder | PORTED | ported_coverage Dispatcher.CallbackHandlersRunInRegistrationOrder |
| CallbackListenerExceptionPropagatesAndStopsLaterListeners | CHANGED | ported_coverage Dispatcher.HandlerErrorDoesNotStopLaterHandlers (later listeners still run; C-4) |
| UpdateWithoutCallbackQueryDoesNotCallCallbackListeners | PORTED | ported_coverage Dispatcher.UpdateWithoutCallbackQueryIsNotRouted |
| DocsExampleCallbackAndMessageHandling | PARTIAL | examples/botapi105/inline-keyboard (uncompiled) shows the same flow |

## InlineKeyboardValidation.cpp (13)

| Inherited test | Status | New location or reason |
|---|---|---|
| EachSingleActionIsAccepted | PARTIAL | validate_test ValidCallbackButtonPasses and UrlSchemesAreLimited; not every action |
| ButtonWithoutActionIsRejected | COVERED | validate_test NoActionIsRejected |
| ButtonWithTwoActionsIsRejected | COVERED | validate_test TwoActionsAreRejected |
| EveryActionPairIsRejected | PORTED | ported_coverage InlineKeyboard.EveryActionPairIsRejected (four representative pairs) |
| DisabledIsNotCountedAsAction | CHANGED | D-DISABLED resolved from the spec: disabled counts as a type field (validate_test DisabledIsOneOfTypeFields) |
| CallbackDataLengthBounds | COVERED | validate_test CallbackDataLimitIs64Bytes |
| EmptyMarkupIsValidForRemoval | PORTED | ported_coverage InlineKeyboard.EmptyRowAndEmptyMarkupAreAccepted |
| MultiRowMultiButtonMarkupIsValid | PORTED | ported_coverage InlineKeyboard.MultiRowMarkupIsValid |
| LargeValidMarkupIsValid | PARTIAL | the multi-row test; no size stress case |
| NullButtonIsRejectedWithPosition | PORTED | ported_coverage InlineKeyboard.ErrorNamesRowAndColumn |
| InvalidButtonInsideMarkupIsRejectedWithPosition | PORTED | ported_coverage InlineKeyboard.ErrorNamesRowAndColumn (null case; the invalid-content case is covered by validate_test) |
| EmptyRowIsAcceptedByTheLibrary | PORTED | ported_coverage InlineKeyboard.EmptyRowAndEmptyMarkupAreAccepted |
| DocsExampleBuildsValidKeyboard | PARTIAL | examples/botapi105/inline-keyboard (uncompiled) |

## TgLongPoll.cpp (7)

| Inherited test | Status | New location or reason |
|---|---|---|
| StartDispatchesPreviousUpdatesAndAdvancesOffset | COVERED | poll_test AdvancesOffsetAfterEachUpdate |
| StopCancelsActiveRequest | PORTED | ported_coverage Poll.StopRequestEndsLoopWithoutFurtherRequests |
| StartLoopRejectsConcurrentInvocation | PORTED | ported_coverage Bot.StartPollingIsIdempotent (a second start is a no-op) |
| StopReportsCancellationToErrorHandler | CHANGED | cancellation is not an error in the new layer; the error handler is not called for it (C-4) |
| SignalStopsLoop | N/A | signal handling belongs to the caller |
| StartLoopPropagatesRequestErrors | CHANGED | errors are logged and retried with backoff (poll_test ApiErrorIsLoggedAndPollingContinues) |
| StartLoopHandlesRequestErrors | COVERED | poll_test ApiErrorIsLoggedAndPollingContinues |

## TgWebhookServer.cpp (6)

| Inherited test | Status | New location or reason |
|---|---|---|
| DispatchesOnlyUpdatesSentToConfiguredPath | PORTED | webhook_loopback_test WrongPathIsNotFound (404, nothing dispatched) |
| UsesBotTokenAsDefaultPath | CHANGED | the default path is /webhook; the token is never placed in the URL path (C-3) |
| KeepsFirstMessageAliveWhileNextListenerRuns | N/A | ownership is by shared_ptr per update; no listener lifetime rule to test |
| ReleasesMessageAfterRequestCompletes | OPEN | memory release; WSL AddressSanitizer run |
| KeepsConcurrentUpdatesIndependent | PORTED | webhook_loopback_test ConcurrentValidUpdatesAreBothDispatched |
| DispatchesUpdateFromUnixSocket | N/A | no Unix socket listener in the new layer (C-3) |

## TypesJson.cpp (20)

| Inherited test | Status | New location or reason |
|---|---|---|
| GeneratedDiscriminatorHasLegacyConstantAndDefault | COVERED | codec_test DiscriminatorIsWrittenByDefault |
| PreservesLegacyEnums | N/A | enums are strings in the spec model; no legacy enum mapping (C-2) |
| ParsesGeneratedObjectWithNestedObject | COVERED | codec_test DecodesMessageAndIgnoresUnknownFields (nested chat) |
| SerializeGeneratedObjectPreservesJsonTypes | OPEN | round trip of mixed scalar types; add fixture |
| ParseGeneratedObjectRejectsMissingRequiredField | COVERED | codec_test MissingRequiredFieldThrows |
| ParseGeneratedObjectTreatsOptionalNullAsDefault | PORTED | ported_coverage Codec.OptionalNullDecodesToAbsent |
| RoundTripPreservesNestedObjectArray | OPEN | nested array round trip; add fixture |
| ParsesMessageGenerationStoppedUpdate | OPEN | update kind stopped_message_generation; add fixture (routing exists) |
| ParsesRichMessageBlock | PARTIAL | codec_test RichTextParsesStringListAndObject; block fixture not asserted |
| ParseGeneratedObjectRejectsWrongFieldType | PORTED | ported_coverage Codec.WrongScalarTypeIsParseError (scalar form); object form OPEN |
| ParseGeneratedObjectRejectsMalformedJson | COVERED | client_test NonJsonResponseIsTransportError |
| ParsesUnionAsMatchingTelegramType | COVERED | codec_test TaggedUnionDecodesByDiscriminator |
| ParsesUnionMemberWithoutAdditionalFields | OPEN | fixture needed |
| ParsesUnionUsingStatusDiscriminator | OPEN | ChatMember status discriminator; fixture needed |
| ParsesUnionUsingSourceDiscriminator | OPEN | source discriminator; fixture needed |
| RejectsUnionObjectWithUnknownDiscriminator | COVERED | codec_test UnknownDiscriminatorThrowsUnknownVariant |
| RejectsStructurallyMatchingUnionMemberWithWrongDiscriminator | OPEN | needs a fixture where the structure matches but the tag does not |
| RejectsObjectUsedInsteadOfArray | PORTED | ported_coverage Codec.RejectsObjectWhereArrayExpected |
| RejectsNullRequiredNestedObject | OPEN | fixture needed |
| MissingOptionalFieldsResetReusedObject | N/A | decoding always builds a fresh object; there is no reuse path |

## Summary

| Status | Count |
|---|---|
| PORTED | 21 |
| COVERED | 22 |
| PARTIAL | 10 |
| CHANGED | 8 |
| N/A | 19 |
| OPEN | 30 |

The OPEN rows are the honest gap. They are listed in VALIDATION_PENDING.md (pass 10 items) and must be closed before the removal patch is applied.

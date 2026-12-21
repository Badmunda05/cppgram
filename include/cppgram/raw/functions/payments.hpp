// SPDX-License-Identifier: MIT
// CppGram raw API — payments namespace functions.
//
// Auto-generated section: using-declarations for every payments_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::payments.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/payments.hpp>
//   cppgram::raw::payments::payments_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::payments;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::payments {
    using ::cppgram::mtproto::tl::functions::payments_applyGiftCode;
    using ::cppgram::mtproto::tl::functions::payments_assignAppStoreTransaction;
    using ::cppgram::mtproto::tl::functions::payments_assignPlayMarketTransaction;
    using ::cppgram::mtproto::tl::functions::payments_botCancelStarsSubscription;
    using ::cppgram::mtproto::tl::functions::payments_canPurchaseStore;
    using ::cppgram::mtproto::tl::functions::payments_changeStarsSubscription;
    using ::cppgram::mtproto::tl::functions::payments_checkCanSendGift;
    using ::cppgram::mtproto::tl::functions::payments_checkGiftCode;
    using ::cppgram::mtproto::tl::functions::payments_clearSavedInfo;
    using ::cppgram::mtproto::tl::functions::payments_connectStarRefBot;
    using ::cppgram::mtproto::tl::functions::payments_convertStarGift;
    using ::cppgram::mtproto::tl::functions::payments_craftStarGift;
    using ::cppgram::mtproto::tl::functions::payments_createOnrampSession;
    using ::cppgram::mtproto::tl::functions::payments_createStarGiftCollection;
    using ::cppgram::mtproto::tl::functions::payments_deleteStarGift;
    using ::cppgram::mtproto::tl::functions::payments_deleteStarGiftCollection;
    using ::cppgram::mtproto::tl::functions::payments_depositStarGift;
    using ::cppgram::mtproto::tl::functions::payments_displayStarGift;
    using ::cppgram::mtproto::tl::functions::payments_editConnectedStarRefBot;
    using ::cppgram::mtproto::tl::functions::payments_exportInvoice;
    using ::cppgram::mtproto::tl::functions::payments_fulfillStarsSubscription;
    using ::cppgram::mtproto::tl::functions::payments_getBankCardData;
    using ::cppgram::mtproto::tl::functions::payments_getConnectedStarRefBot;
    using ::cppgram::mtproto::tl::functions::payments_getConnectedStarRefBots;
    using ::cppgram::mtproto::tl::functions::payments_getCraftStarGifts;
    using ::cppgram::mtproto::tl::functions::payments_getCurrencyRates;
    using ::cppgram::mtproto::tl::functions::payments_getGiveawayInfo;
    using ::cppgram::mtproto::tl::functions::payments_getOnrampAvailability;
    using ::cppgram::mtproto::tl::functions::payments_getOnrampBaseCurrencies;
    using ::cppgram::mtproto::tl::functions::payments_getOnrampLimits;
    using ::cppgram::mtproto::tl::functions::payments_getOnrampProviders;
    using ::cppgram::mtproto::tl::functions::payments_getOnrampQuote;
    using ::cppgram::mtproto::tl::functions::payments_getPaymentForm;
    using ::cppgram::mtproto::tl::functions::payments_getPaymentReceipt;
    using ::cppgram::mtproto::tl::functions::payments_getPremiumGiftCodeOptions;
    using ::cppgram::mtproto::tl::functions::payments_getResaleStarGifts;
    using ::cppgram::mtproto::tl::functions::payments_getSavedInfo;
    using ::cppgram::mtproto::tl::functions::payments_getSavedStarGift;
    using ::cppgram::mtproto::tl::functions::payments_getSavedStarGifts;
    using ::cppgram::mtproto::tl::functions::payments_getStarGiftActiveAuctions;
    using ::cppgram::mtproto::tl::functions::payments_getStarGiftAuctionAcquiredGifts;
    using ::cppgram::mtproto::tl::functions::payments_getStarGiftAuctionState;
    using ::cppgram::mtproto::tl::functions::payments_getStarGiftCollections;
    using ::cppgram::mtproto::tl::functions::payments_getStarGiftUpgradeAttributes;
    using ::cppgram::mtproto::tl::functions::payments_getStarGiftUpgradePreview;
    using ::cppgram::mtproto::tl::functions::payments_getStarGiftWithdrawalUrl;
    using ::cppgram::mtproto::tl::functions::payments_getStarGifts;
    using ::cppgram::mtproto::tl::functions::payments_getStarsGiftOptions;
    using ::cppgram::mtproto::tl::functions::payments_getStarsGiveawayOptions;
    using ::cppgram::mtproto::tl::functions::payments_getStarsRevenueAdsAccountUrl;
    using ::cppgram::mtproto::tl::functions::payments_getStarsRevenueStats;
    using ::cppgram::mtproto::tl::functions::payments_getStarsRevenueWithdrawalUrl;
    using ::cppgram::mtproto::tl::functions::payments_getStarsStatus;
    using ::cppgram::mtproto::tl::functions::payments_getStarsSubscriptions;
    using ::cppgram::mtproto::tl::functions::payments_getStarsTopupOptions;
    using ::cppgram::mtproto::tl::functions::payments_getStarsTransactions;
    using ::cppgram::mtproto::tl::functions::payments_getStarsTransactionsByID;
    using ::cppgram::mtproto::tl::functions::payments_getSuggestedStarRefBots;
    using ::cppgram::mtproto::tl::functions::payments_getUniqueStarGift;
    using ::cppgram::mtproto::tl::functions::payments_getUniqueStarGiftValueInfo;
    using ::cppgram::mtproto::tl::functions::payments_launchPrepaidGiveaway;
    using ::cppgram::mtproto::tl::functions::payments_refundStarsCharge;
    using ::cppgram::mtproto::tl::functions::payments_reorderStarGiftCollections;
    using ::cppgram::mtproto::tl::functions::payments_resolveStarGiftOffer;
    using ::cppgram::mtproto::tl::functions::payments_saveStarGift;
    using ::cppgram::mtproto::tl::functions::payments_sendPaymentForm;
    using ::cppgram::mtproto::tl::functions::payments_sendStarGiftOffer;
    using ::cppgram::mtproto::tl::functions::payments_sendStarsForm;
    using ::cppgram::mtproto::tl::functions::payments_toggleChatStarGiftNotifications;
    using ::cppgram::mtproto::tl::functions::payments_toggleStarGiftsPinnedToTop;
    using ::cppgram::mtproto::tl::functions::payments_transferStarGift;
    using ::cppgram::mtproto::tl::functions::payments_updateStarGiftCollection;
    using ::cppgram::mtproto::tl::functions::payments_updateStarGiftPrice;
    using ::cppgram::mtproto::tl::functions::payments_upgradeStarGift;
    using ::cppgram::mtproto::tl::functions::payments_validateRequestedInfo;
    using ::cppgram::mtproto::tl::functions::payments_withdrawStarGift;

} // namespace cppgram::raw::payments

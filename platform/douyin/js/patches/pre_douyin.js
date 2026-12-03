/* Pre-JS injected before Emscripten runtime in Douyin Mini Game */
var window = (typeof GameGlobal !== 'undefined' && GameGlobal.window) ? GameGlobal.window : (typeof window !== 'undefined' ? window : {});
var document = window.document || (typeof GameGlobal !== 'undefined' ? GameGlobal.document : undefined);
var navigator = window.navigator || (typeof GameGlobal !== 'undefined' ? GameGlobal.navigator : { userAgent: 'DouyinMiniGame' });
var self = window;
var performance = window.performance || (typeof GameGlobal !== 'undefined' ? GameGlobal.performance : { now: function () { return Date.now(); } });
var crypto = window.crypto || (typeof GameGlobal !== 'undefined' && GameGlobal.crypto) || (typeof globalThis !== 'undefined' && globalThis.crypto) || { getRandomValues: function (arr) { for (var i = 0; i < arr.length; i++) { arr[i] = Math.floor(Math.random() * 256); } return arr; } };

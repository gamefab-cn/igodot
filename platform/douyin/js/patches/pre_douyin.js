/* Pre-JS injected before Emscripten runtime in Douyin Mini Game */
var window = (typeof GameGlobal !== 'undefined' && (GameGlobal.__godotWindow || GameGlobal.window)) || (typeof window !== 'undefined' ? window : {});
var document = (typeof GameGlobal !== 'undefined' && GameGlobal.__godotDocument) || window.document || (typeof GameGlobal !== 'undefined' ? GameGlobal.document : undefined);
var navigator = (typeof GameGlobal !== 'undefined' && GameGlobal.__godotNavigator) || window.navigator || (typeof GameGlobal !== 'undefined' ? GameGlobal.navigator : { userAgent: 'DouyinMiniGame' });
var self = window;
var performance = (typeof GameGlobal !== 'undefined' && GameGlobal.performance) || window.performance || { now: function () { return Date.now(); } };
var crypto = (typeof GameGlobal !== 'undefined' && GameGlobal.crypto) || window.crypto || (typeof globalThis !== 'undefined' && globalThis.crypto) || { getRandomValues: function (arr) { for (var i = 0; i < arr.length; i++) { arr[i] = Math.floor(Math.random() * 256); } return arr; } };

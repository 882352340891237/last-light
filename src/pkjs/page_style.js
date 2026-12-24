// The settings page's style, on top of Clay's. Names that start with "ll-" are for the parts that there is one of. The
// -webkit- copies are for old Android web views.
module.exports = [
  'html body{background:#0b0d10;padding:0 10px;overflow-x:hidden;font-size:15px;line-height:1.35}',
  'form.inputs{max-width:560px;margin:0 auto}',

  // Clay's own buttons are at least 12rem wide, in capitals and with a margin. In the Pebble app its style sheet comes
  // after this one, so these have to win whatever the order, or the page gets wider than the phone.
  'button[data-a]{min-width:0!important;max-width:100%;margin:0!important;text-transform:none!important;' +
    'font-family:inherit!important;letter-spacing:normal!important;box-shadow:none}',
  'button{font:inherit;color:inherit}',
  '[data-a]{cursor:pointer;-webkit-tap-highlight-color:rgba(255,255,255,.15)}',
  'button:focus-visible,[tabindex]:focus-visible{outline:3px solid #ffeaa8;outline-offset:2px}',
  '#main-form .hide,.ll-hide,.ll-off,.component-submit{display:none!important}',
  '.ll-tabs button{min-height:36px;padding:3px;border:0;border-radius:6px;background:#2d343d;' +
    'font-size:15px!important;line-height:1.2!important;overflow:hidden;text-overflow:ellipsis;' +
    'white-space:nowrap}',
  '.ll-tabs button[aria-pressed=true],.choices button[aria-pressed=true],.pictures button[aria-pressed=true]{' +
    'background:#fff;color:#000}',

  // The watch
  '.face{width:200px;height:228px;background:#000;-webkit-transform-origin:0 0;transform-origin:0 0;' +
    'position:relative;overflow:hidden;text-align:left;font-size:15px;line-height:17px}',
  '.face img,.strip img,.pictures img,.sheet img{image-rendering:pixelated;display:block;max-width:none}',
  '.no-picture{color:#fff;font-weight:normal;font-size:15px;line-height:15px;white-space:nowrap}',
  '.tap-area{position:absolute}',
  'html:not(.ll-live) .ll-watch .screen{display:none}',

  // Sections: one line each, with what is set now on the right
  '.section{background:#1a1e23!important;border-radius:7px!important;margin:0 0 4px!important;' +
    'overflow:visible!important;box-shadow:none!important}',
  '.section .component{padding:0!important;margin:0!important}',
  '.section>.component:after{background:#343b44!important}',
  '#main-form>.component-heading{padding:12px 12px 4px}',
  '#main-form>.component-heading h4{font-family:inherit;font-weight:normal;letter-spacing:normal;' +
    'font-size:14px;line-height:1.3;text-transform:none;color:#b4bcc6;margin:0}',
  '.section>.component-heading:first-child{background:none!important;border:0!important;height:auto!important}',
  '.ll-head{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:10px;' +
    'width:100%;min-height:44px;padding:6px 34px 6px 12px;border:0;background:none;text-align:left;' +
    'position:relative;line-height:1.25;font-size:16px;border-radius:7px}',
  '.ll-head small{-webkit-flex:1 1 0;flex:1 1 0;min-width:0;text-align:right;color:#b4bcc6;font-size:13px;' +
    'overflow:hidden;text-overflow:ellipsis;white-space:nowrap}',
  '.ll-head:after{content:"";position:absolute;right:14px;top:50%;margin-top:-6px;width:8px;height:8px;' +
    'border:solid #ff4700;border-width:0 2px 2px 0;-webkit-transform:rotate(45deg);transform:rotate(45deg)}',
  '.ll-open .ll-head:after{margin-top:-2px;-webkit-transform:rotate(-135deg);transform:rotate(-135deg)}',
  '.section:not(.ll-open)>*:not(:first-child){display:none!important}',

  // Clay's own controls, closer together
  '.section .component label{padding:7px 12px;min-height:40px;font-size:15px;line-height:1.3}',
  '.section .component .description{padding:0 12px 8px;font-size:13px;line-height:1.35;color:#b4bcc6}',
  '.section .component-text{padding:8px 12px!important;font-size:13px;line-height:1.4;color:#b4bcc6}',
  '.section .component-text p{font-size:13px;line-height:1.4}',
  '.section .component-input label{display:-webkit-flex;display:flex}',
  '.section .component-input .label{padding:0;-webkit-flex:1;flex:1}',
  '.section .component-input .input{margin:0 0 0 10px;width:55%;max-width:55%;min-width:0;height:auto}',
  '.section .component-input input{min-height:34px;padding:4px 8px}',

  // This page's own controls
  '.control{padding:8px 12px;border-bottom:1px solid #343b44}',
  '.control h5{font-size:15px;font-weight:normal;margin:0 0 6px;text-transform:none;line-height:1.3}',
  '.control p{color:#b4bcc6;font-size:13px;line-height:1.35;margin:6px 0 0}',
  '.component .control{border:0}',
  '.control.inline{display:-webkit-flex;display:flex;-webkit-flex-wrap:wrap;flex-wrap:wrap;' +
    '-webkit-align-items:center;align-items:center;-webkit-justify-content:space-between;' +
    'justify-content:space-between;gap:6px 10px}',
  '.control.inline h5{margin:0}',
  '.control.inline .pick{width:auto;-webkit-flex:0 1 auto;flex:0 1 auto}',
  '.choices{display:-webkit-flex;display:flex;-webkit-flex-wrap:wrap;flex-wrap:wrap;gap:5px}',
  '.choices button,.plain{min-height:36px;padding:4px 10px;border:0;border-radius:6px;background:#2d343d;' +
    'font-size:14px;line-height:1.2}',
  '.choices.two{display:grid;grid-template-columns:1fr 1fr;width:100%}',
  '.number{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:4px}',
  '.number b{font-weight:normal;min-width:62px;text-align:center;font-size:16px}',
  '.number .step{height:36px}',
  '.pictures{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:6px}',
  '.pictures.three{grid-template-columns:repeat(3,minmax(0,1fr))}',
  '.pictures.four{grid-template-columns:repeat(4,minmax(0,1fr))}',
  '.pictures button{display:-webkit-flex;display:flex;-webkit-flex-direction:column;flex-direction:column;' +
    '-webkit-justify-content:flex-start;justify-content:flex-start;padding:4px 4px 6px;border:0;' +
    'border-radius:6px;background:#2d343d;text-align:left;line-height:1.2;font-size:13px;overflow:hidden}',
  '.pictures .picture:empty{display:none}',
  '.pictures .picture{display:block;width:100%;-webkit-flex:none;flex:none;background:#000;border-radius:3px;' +
    'overflow:hidden;position:relative;margin-bottom:4px}',
  '.pictures .picture img{width:100%;height:auto;image-rendering:auto}',
  '.step{-webkit-flex:none;flex:none;width:42px;border:0;border-radius:6px;background:#2d343d;font-size:18px;' +
    'padding:0}',
  '.step[disabled]{opacity:.25}',
  '.strip{display:block;width:200px;max-width:100%;overflow:hidden;background:#000;margin-top:3px;' +
    'padding:1px 0;border-radius:2px}',
  '.strip>img{max-width:100%;height:auto}',
  '.swipe-map{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1.15fr) minmax(0,1fr);gap:4px}',
  '.swipe-map button{border:0;border-radius:6px;background:#2d343d;min-height:52px;padding:4px;' +
    'font-size:14px;line-height:1.2;overflow-wrap:break-word}',
  '.swipe-map small{display:block;color:#b4bcc6;font-size:12px;margin-bottom:2px}',
  '.swipe-map .middle{display:grid;gap:4px}',
  '.swipe-map .middle button{min-height:46px}',
  '.swipe-map .middle button+button{background:#fff;color:#000}',
  '.swipe-map .middle button+button small{color:#444}',
  '.swipe-map .middle button:first-child{background:#00468c}',
  '.swipe-map .middle button:first-child small{color:#d5e6fa}',
  '.app-grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:4px}',
  '.app-grid button{min-height:46px;border:0;border-radius:6px;background:#2d343d;padding:4px;font-size:14px;' +
    'line-height:1.2;overflow:hidden}',
  '.pick{width:100%;min-height:38px;padding:5px 10px;border:0;border-radius:6px;background:#2d343d;' +
    'text-align:left;font-size:14px;line-height:1.25}',

  // The bar with Save
  '.ll-bar{position:fixed;left:0;right:0;bottom:0;z-index:20;background:#0b0d10;border-top:1px solid #343b44;' +
    'padding:6px 12px;padding-bottom:calc(6px + env(safe-area-inset-bottom,0px));display:-webkit-flex;' +
    'display:flex;-webkit-align-items:center;align-items:center;gap:4px}',
  '.ll-bar span{-webkit-flex:1;flex:1;font-size:14px;line-height:1.25}',
  'button.save{min-height:42px;padding:6px 22px;border:0;border-radius:6px;background:#ff4700;color:#000;' +
    'font-size:17px}',

  // The header: the watch, the presets, undo and the menu. It's smaller on a short screen, and scrolls away on a very
  // short one.
  '.ll-watch{position:-webkit-sticky;position:sticky;top:0;z-index:15;background:#0b0d10;' +
    'border-bottom:1px solid #343b44;margin:0 -10px;padding:8px 12px;display:-webkit-flex;display:flex;' +
    '-webkit-justify-content:center;justify-content:center;gap:12px}',
  '.ll-watch .screen{width:136px;height:155px;overflow:hidden;border-radius:7px;box-shadow:0 0 0 2px #3b4450;' +
    '-webkit-flex:none;flex:none}',
  '.ll-watch .face{-webkit-transform:scale(.68);transform:scale(.68)}',
  '.ll-watch .side{-webkit-flex:1;flex:1;min-width:0;max-width:400px;display:-webkit-flex;display:flex;' +
    '-webkit-flex-direction:column;flex-direction:column;gap:5px}',
  '.ll-state{font-size:13px;line-height:1.2;min-height:18px;color:#b4bcc6}',
  '.ll-state i{display:inline-block;width:8px;height:8px;border-radius:4px;background:#5fd38a;margin-right:6px}',
  '.ll-state i.wait{background:#ffcf9e}',
  '.ll-tabs{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:5px}',
  '.ll-tools{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:5px;margin-top:auto}',
  '.ll-tools button{height:40px;padding:0;border:0;border-radius:6px;background:#2d343d;color:#fff}',
  '.ll-tools button:disabled{opacity:.4}',
  '.ll-tools svg{display:block;margin:0 auto}',
  '@media(max-height:620px){.ll-watch{padding:6px 12px}.ll-watch .screen{width:100px;height:114px}' +
    '.ll-watch .face{-webkit-transform:scale(.5);transform:scale(.5)}.ll-tabs button{min-height:28px;' +
    'font-size:14px!important}.ll-tools button{height:30px}.ll-watch .side,.ll-tabs,.ll-tools{gap:4px}' +
    '.ll-state{min-height:16px}}',
  '@media(max-height:400px){.ll-watch{position:static}}',

  // The list of what's on the face: a card for the map, for the time and for each row
  '.card-head{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center}',
  '.card-head .card-body{-webkit-flex:1;flex:1;min-width:0}',
  '.card .ll-head{min-height:48px;padding:4px 0 4px 12px}',
  '.card .ll-head:after{display:none}',
  '.card .ll-head b{-webkit-flex:1 1 0;flex:1 1 0;min-width:0;font-weight:normal;font-size:16px;' +
    'overflow:hidden;text-overflow:ellipsis}',
  '.card .ll-head b small{display:block;text-align:left;white-space:normal}',
  '.card-picture{-webkit-flex:0 1 auto;flex:0 1 auto;max-width:56%;border-radius:3px;overflow:hidden;' +
    'background:#000}',
  '.card-picture img{display:block;max-width:100%;height:auto;image-rendering:auto}',
  '.card-picture.strip{margin:0;width:170px}',
  '.handle{-webkit-flex:none;flex:none;width:44px;height:46px;position:relative;touch-action:none;' +
    'cursor:grab;-webkit-user-select:none;user-select:none}',
  '.handle:before{content:"";position:absolute;left:13px;top:16px;width:18px;height:8px;' +
    'box-sizing:border-box;border:solid #8a94a0;border-width:2px 0}',
  '.handle:after{content:"";position:absolute;left:13px;top:28px;width:18px;border-top:2px solid #8a94a0}',
  '.card.none{background:none!important;box-shadow:inset 0 0 0 1px #55606d!important}',
  '.card.none .ll-head{-webkit-justify-content:center;justify-content:center;color:#d5dbe2;padding-left:44px}',
  '.card.dim .ll-head b,.card.dim .card-picture{opacity:.5}',
  '.card .ll-head b small.warning{color:#ffcf9e}',

  // While something is dragged
  '.lifted{position:relative;z-index:5;background:#333d49!important;box-shadow:0 8px 20px #000,' +
    '0 0 0 2px #ff4700!important}',
  '.sorting .sort{-webkit-transition:-webkit-transform .12s;transition:transform .12s}',
  '.sorting .lifted{-webkit-transition:none;transition:none}',
  '.sorting{-webkit-user-select:none;user-select:none}',

  // Inside a card
  '.actions{display:-webkit-flex;display:flex;gap:5px}',
  '.actions .plain{min-height:40px}',
  '.actions .plain:first-child{-webkit-flex:1;flex:1}',
  '.actions .step{height:40px}',
  '.link{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:10px;width:100%;' +
    'min-height:40px;padding:5px 12px;border:0;border-bottom:1px solid #4c5866;background:none;text-align:left;' +
    'font-size:15px;line-height:1.35!important}',
  '.link small{-webkit-flex:1;flex:1;min-width:0;text-align:right;color:#b4bcc6;font-size:13px;' +
    'overflow:hidden;text-overflow:ellipsis;white-space:nowrap}',
  '.link:after{content:"";-webkit-flex:none;flex:none;width:7px;height:7px;margin:0 4px;border:solid #ff4700;' +
    'border-width:2px 2px 0 0;-webkit-transform:rotate(45deg);transform:rotate(45deg)}',
  '.link[aria-expanded=false]:after{margin-top:-5px;-webkit-transform:rotate(135deg);transform:rotate(135deg)}',
  '.link[aria-expanded=true]:after{margin-top:5px;-webkit-transform:rotate(-45deg);transform:rotate(-45deg)}',
  '.sub{background:#2a323c}',
  '.sub:not(.on){display:none!important}',

  // Pop-ups, and the items beside the map
  '.items{background:#1a1e23;border-radius:7px;margin-bottom:5px}',
  '.items:empty{display:none}',
  '.item{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;min-height:42px;' +
    'border-radius:7px}',
  '.item .item-button{-webkit-flex:1;flex:1;min-width:0;display:-webkit-flex;display:flex;' +
    '-webkit-align-items:center;align-items:center;gap:10px;min-height:42px;padding:3px 0 3px 8px;border:0;' +
    'background:none;text-align:left;font-size:15px;line-height:1.2}',
  '.item .item-button span:last-child{min-width:0}',
  '.item .item-button small{display:block;color:#ffcf9e;font-size:13px}',
  '.item .item-remove{-webkit-flex:none;flex:none;width:40px;height:42px;border:0;padding:0;background:none;' +
    'color:#b4bcc6;font-size:21px}',
  '.item .handle{height:42px;margin-top:-4px}',
  '.item .item-place{color:#b4bcc6;font-size:13px;padding:0 34px 0 6px;-webkit-flex:none;flex:none;' +
    'margin-left:auto}',
  '.item .item-button .item-place{padding-right:12px}',
  '.more-arrow:after{content:"";display:inline-block;width:7px;height:7px;margin:0 3px 3px 12px;' +
    'border:solid #ff4700;border-width:0 2px 2px 0;-webkit-transform:rotate(45deg);transform:rotate(45deg)}',
  '.brief .description{display:none!important}',
  '.item-picture{width:72px;height:19px;background:#000;border-radius:3px;-webkit-flex:none;flex:none;' +
    'padding:2px 0 0 3px;box-sizing:border-box;overflow:hidden}',
  '.item-picture img{display:block;image-rendering:pixelated}',
  '.add{width:100%;min-height:40px;border:1px dashed #6b7786;border-radius:7px;background:none;color:#d5dbe2;' +
    'font-size:15px;line-height:1.35!important}',
  '.control.own-row p{margin:0 0 12px}',

  // The items of a row of your own
  '.chips{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:8px}',
  '.chip{position:relative;min-width:0;background:#4a5665;border-radius:6px;touch-action:pan-y;' +
    '-webkit-user-select:none;user-select:none}',
  '.chip .chip-button{display:-webkit-flex;display:flex;-webkit-flex-direction:column;flex-direction:column;' +
    '-webkit-align-items:center;align-items:center;-webkit-justify-content:center;justify-content:center;' +
    'gap:3px;width:100%;min-height:56px;padding:9px 2px 4px;border:0;background:none;font-size:12px;' +
    'line-height:1.15;overflow:hidden}',
  '.chip .chip-button span{display:block;height:17px;max-width:100%;background:#000;border-radius:2px;' +
    'padding:1px 2px 0;box-sizing:border-box;overflow:hidden}',
  '.chip .chip-button img{display:block;image-rendering:auto}',
  '.chip .chip-button small{max-width:100%;font-size:12px;overflow:hidden;text-overflow:ellipsis;' +
    'white-space:nowrap}',
  '.chip .chip-remove{position:absolute;right:-7px;top:-11px;width:26px;height:26px;padding:0;' +
    'border:2px solid #333d49;border-radius:13px;background:#0b0d10;color:#fff;font-size:15px;line-height:20px}',
  '.chips .add{min-height:56px;font-size:22px;padding:0}',

  // Messages at the foot of the screen
  '.toast{position:fixed;left:10px;right:10px;bottom:14px;bottom:calc(14px + env(safe-area-inset-bottom,' +
    '0px));z-index:25;max-width:540px;margin:0 auto;display:none;-webkit-align-items:center;align-items:center;' +
    'gap:10px;min-height:46px;padding:0 6px 0 14px;border-radius:8px;background:#fff;color:#000;font-size:15px;' +
    'line-height:1.25}',
  '.toast.on{display:-webkit-flex;display:flex}',
  '.toast span{-webkit-flex:1;flex:1;padding:6px 0}',
  '.toast .plain{background:#0b0d10;color:#fff;padding:0 16px}',
  '.ll-bar:not(.ll-hide)~.toast{bottom:68px;bottom:calc(68px + env(safe-area-inset-bottom,0px))}',

  // Clay makes the page exactly one screen high, which hid the last button behind the bar
  'html,body{height:auto!important;min-height:0!important}',
  '#main-form{padding-bottom:84px!important;padding-bottom:calc(84px + env(safe-area-inset-bottom,' +
    '0px))!important}',

  // The open section is lighter than the closed ones, and so are the buttons and lines in it
  '.section.ll-open{background:#333d49!important;margin-bottom:10px!important}',
  '.section.ll-open>.component:after{background:#4c5866!important}',
  '.ll-open .control{border-color:#4c5866}',
  '.ll-open .choices button,.ll-open .plain,.ll-open .pictures button,.ll-open .step,' +
    '.ll-open .swipe-map button,.ll-open .app-grid button,.ll-open .pick{background:#4a5665}',
  '.ll-open .choices button[aria-pressed=true],.ll-open .pictures button[aria-pressed=true]{background:#fff;' +
    'color:#000}',
  '.section.ll-open .component input:not([type=checkbox]){background:#1a1e23!important}',
  '.section.ll-open .component input:not(:checked)~.graphic .slide:before{background:#1a1e23!important}',

  // Backup and reset
  '.sheet .options.backup{padding:10px 12px calc(16px + env(safe-area-inset-bottom,0px))}',
  '.sheet .backup h5{font-size:15px;margin:0 0 6px}',
  '.sheet .backup p{color:#b4bcc6;font-size:13px;line-height:1.35;margin:6px 0 16px}',
  '.sheet .backup p.bad{color:#ffb199}',
  '.sheet .backup textarea{display:block;box-sizing:border-box;width:100%;margin:0 0 6px;padding:8px;' +
    'border:1px solid #4c5866;border-radius:6px;background:#0b0d10;color:#fff;font:13px/1.35 monospace;' +
    'word-break:break-all;resize:none}',
  '.sheet .backup .plain{width:100%;min-height:42px}',
  '.reset{width:100%;min-height:42px;border:1px solid #ff4700!important;border-radius:6px;background:none;' +
    'font-size:15px;line-height:1.35!important}',
  '.ll-end{margin:14px 0 0}',
  '.two{display:grid;grid-template-columns:1fr 1fr;gap:6px}',

  // Sheets that slide over the page, to choose from
  '.shade{position:fixed;top:0;left:0;right:0;bottom:0;z-index:30;background:rgba(0,0,0,.65)}',
  '.sheet{position:absolute;left:0;right:0;bottom:0;max-height:86%;max-width:560px;margin:0 auto;' +
    'display:-webkit-flex;display:flex;-webkit-flex-direction:column;flex-direction:column;background:#1a1e23;' +
    'border-radius:12px 12px 0 0}',
  '.sheet header{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;' +
    'padding:7px 12px;border-bottom:1px solid #343b44;font-size:16px}',
  '.sheet header span{-webkit-flex:1;flex:1}',
  '.control.own-row p.full{margin:10px 0 0;color:#ffb199}',
  '.sheet .item-picture{width:86px}',
  '.sheet .option small{display:block;font-size:13px;opacity:.75}',
  '.sheet h6{margin:10px 10px 2px;font-size:14px;font-weight:normal;line-height:1.3;color:#b4bcc6;' +
    'text-transform:none;letter-spacing:normal}',
  '.sheet .rest{display:none}',
  '.sheet .rest.on{display:block}',
  '.sheet .option.fewer{color:#b4bcc6}',
  '.sheet .options{overflow-y:auto;-webkit-overflow-scrolling:touch;padding:4px 6px 16px}',
  '.sheet .option{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:10px;' +
    'width:100%;min-height:42px;padding:4px 10px;border:0;border-radius:6px;background:none;text-align:left;' +
    'font-size:15px;line-height:1.25}',
  '.sheet .option.tall{display:block}',
  '.sheet .option[aria-pressed=true]{background:#fff;color:#000}',
  '.sheet .view-picture{width:52px;height:59px;border-radius:4px;-webkit-flex:none;flex:none;background:#000;' +
    'overflow:hidden}',
  '.sheet .view-picture img{width:100%;height:auto;image-rendering:auto}'
].join('');

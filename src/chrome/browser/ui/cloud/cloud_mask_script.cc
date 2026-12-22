// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_mask_script.h"

#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"

namespace cloud {

namespace {

// The BIP-39 English word list, from github.com/bitcoin/bips (MIT).
constexpr char kWords[] =
    "abandon ability able about above absent absorb abstract absurd abuse "
    "access accident account accuse achieve acid acoustic acquire across "
    "act action actor actress actual adapt add addict address adjust admit "
    "adult advance advice aerobic affair afford afraid again age agent "
    "agree ahead aim air airport aisle alarm album alcohol alert alien all "
    "alley allow almost alone alpha already also alter always amateur "
    "amazing among amount amused analyst anchor ancient anger angle angry "
    "animal ankle announce annual another answer antenna antique anxiety "
    "any apart apology appear apple approve april arch arctic area arena "
    "argue arm armed armor army around arrange arrest arrive arrow art "
    "artefact artist artwork ask aspect assault asset assist assume asthma "
    "athlete atom attack attend attitude attract auction audit august aunt "
    "author auto autumn average avocado avoid awake aware away awesome "
    "awful awkward axis baby bachelor bacon badge bag balance balcony ball "
    "bamboo banana banner bar barely bargain barrel base basic basket "
    "battle beach bean beauty because become beef before begin behave "
    "behind believe below belt bench benefit best betray better between "
    "beyond bicycle bid bike bind biology bird birth bitter black blade "
    "blame blanket blast bleak bless blind blood blossom blouse blue blur "
    "blush board boat body boil bomb bone bonus book boost border boring "
    "borrow boss bottom bounce box boy bracket brain brand brass brave "
    "bread breeze brick bridge brief bright bring brisk broccoli broken "
    "bronze broom brother brown brush bubble buddy budget buffalo build "
    "bulb bulk bullet bundle bunker burden burger burst bus business busy "
    "butter buyer buzz cabbage cabin cable cactus cage cake call calm "
    "camera camp can canal cancel candy cannon canoe canvas canyon capable "
    "capital captain car carbon card cargo carpet carry cart case cash "
    "casino castle casual cat catalog catch category cattle caught cause "
    "caution cave ceiling celery cement census century cereal certain chair "
    "chalk champion change chaos chapter charge chase chat cheap check "
    "cheese chef cherry chest chicken chief child chimney choice choose "
    "chronic chuckle chunk churn cigar cinnamon circle citizen city civil "
    "claim clap clarify claw clay clean clerk clever click client cliff "
    "climb clinic clip clock clog close cloth cloud clown club clump "
    "cluster clutch coach coast coconut code coffee coil coin collect color "
    "column combine come comfort comic common company concert conduct "
    "confirm congress connect consider control convince cook cool copper "
    "copy coral core corn correct cost cotton couch country couple course "
    "cousin cover coyote crack cradle craft cram crane crash crater crawl "
    "crazy cream credit creek crew cricket crime crisp critic crop cross "
    "crouch crowd crucial cruel cruise crumble crunch crush cry crystal "
    "cube culture cup cupboard curious current curtain curve cushion custom "
    "cute cycle dad damage damp dance danger daring dash daughter dawn day "
    "deal debate debris decade december decide decline decorate decrease "
    "deer defense define defy degree delay deliver demand demise denial "
    "dentist deny depart depend deposit depth deputy derive describe desert "
    "design desk despair destroy detail detect develop device devote "
    "diagram dial diamond diary dice diesel diet differ digital dignity "
    "dilemma dinner dinosaur direct dirt disagree discover disease dish "
    "dismiss disorder display distance divert divide divorce dizzy doctor "
    "document dog doll dolphin domain donate donkey donor door dose double "
    "dove draft dragon drama drastic draw dream dress drift drill drink "
    "drip drive drop drum dry duck dumb dune during dust dutch duty dwarf "
    "dynamic eager eagle early earn earth easily east easy echo ecology "
    "economy edge edit educate effort egg eight either elbow elder electric "
    "elegant element elephant elevator elite else embark embody embrace "
    "emerge emotion employ empower empty enable enact end endless endorse "
    "enemy energy enforce engage engine enhance enjoy enlist enough enrich "
    "enroll ensure enter entire entry envelope episode equal equip era "
    "erase erode erosion error erupt escape essay essence estate eternal "
    "ethics evidence evil evoke evolve exact example excess exchange excite "
    "exclude excuse execute exercise exhaust exhibit exile exist exit "
    "exotic expand expect expire explain expose express extend extra eye "
    "eyebrow fabric face faculty fade faint faith fall false fame family "
    "famous fan fancy fantasy farm fashion fat fatal father fatigue fault "
    "favorite feature february federal fee feed feel female fence festival "
    "fetch fever few fiber fiction field figure file film filter final find "
    "fine finger finish fire firm first fiscal fish fit fitness fix flag "
    "flame flash flat flavor flee flight flip float flock floor flower "
    "fluid flush fly foam focus fog foil fold follow food foot force forest "
    "forget fork fortune forum forward fossil foster found fox fragile "
    "frame frequent fresh friend fringe frog front frost frown frozen fruit "
    "fuel fun funny furnace fury future gadget gain galaxy gallery game gap "
    "garage garbage garden garlic garment gas gasp gate gather gauge gaze "
    "general genius genre gentle genuine gesture ghost giant gift giggle "
    "ginger giraffe girl give glad glance glare glass glide glimpse globe "
    "gloom glory glove glow glue goat goddess gold good goose gorilla "
    "gospel gossip govern gown grab grace grain grant grape grass gravity "
    "great green grid grief grit grocery group grow grunt guard guess guide "
    "guilt guitar gun gym habit hair half hammer hamster hand happy harbor "
    "hard harsh harvest hat have hawk hazard head health heart heavy "
    "hedgehog height hello helmet help hen hero hidden high hill hint hip "
    "hire history hobby hockey hold hole holiday hollow home honey hood "
    "hope horn horror horse hospital host hotel hour hover hub huge human "
    "humble humor hundred hungry hunt hurdle hurry hurt husband hybrid ice "
    "icon idea identify idle ignore ill illegal illness image imitate "
    "immense immune impact impose improve impulse inch include income "
    "increase index indicate indoor industry infant inflict inform inhale "
    "inherit initial inject injury inmate inner innocent input inquiry "
    "insane insect inside inspire install intact interest into invest "
    "invite involve iron island isolate issue item ivory jacket jaguar jar "
    "jazz jealous jeans jelly jewel job join joke journey joy judge juice "
    "jump jungle junior junk just kangaroo keen keep ketchup key kick kid "
    "kidney kind kingdom kiss kit kitchen kite kitten kiwi knee knife knock "
    "know lab label labor ladder lady lake lamp language laptop large later "
    "latin laugh laundry lava law lawn lawsuit layer lazy leader leaf learn "
    "leave lecture left leg legal legend leisure lemon lend length lens "
    "leopard lesson letter level liar liberty library license life lift "
    "light like limb limit link lion liquid list little live lizard load "
    "loan lobster local lock logic lonely long loop lottery loud lounge "
    "love loyal lucky luggage lumber lunar lunch luxury lyrics machine mad "
    "magic magnet maid mail main major make mammal man manage mandate mango "
    "mansion manual maple marble march margin marine market marriage mask "
    "mass master match material math matrix matter maximum maze meadow mean "
    "measure meat mechanic medal media melody melt member memory mention "
    "menu mercy merge merit merry mesh message metal method middle midnight "
    "milk million mimic mind minimum minor minute miracle mirror misery "
    "miss mistake mix mixed mixture mobile model modify mom moment monitor "
    "monkey monster month moon moral more morning mosquito mother motion "
    "motor mountain mouse move movie much muffin mule multiply muscle "
    "museum mushroom music must mutual myself mystery myth naive name "
    "napkin narrow nasty nation nature near neck need negative neglect "
    "neither nephew nerve nest net network neutral never news next nice "
    "night noble noise nominee noodle normal north nose notable note "
    "nothing notice novel now nuclear number nurse nut oak obey object "
    "oblige obscure observe obtain obvious occur ocean october odor off "
    "offer office often oil okay old olive olympic omit once one onion "
    "online only open opera opinion oppose option orange orbit orchard "
    "order ordinary organ orient original orphan ostrich other outdoor "
    "outer output outside oval oven over own owner oxygen oyster ozone pact "
    "paddle page pair palace palm panda panel panic panther paper parade "
    "parent park parrot party pass patch path patient patrol pattern pause "
    "pave payment peace peanut pear peasant pelican pen penalty pencil "
    "people pepper perfect permit person pet phone photo phrase physical "
    "piano picnic picture piece pig pigeon pill pilot pink pioneer pipe "
    "pistol pitch pizza place planet plastic plate play please pledge pluck "
    "plug plunge poem poet point polar pole police pond pony pool popular "
    "portion position possible post potato pottery poverty powder power "
    "practice praise predict prefer prepare present pretty prevent price "
    "pride primary print priority prison private prize problem process "
    "produce profit program project promote proof property prosper protect "
    "proud provide public pudding pull pulp pulse pumpkin punch pupil puppy "
    "purchase purity purpose purse push put puzzle pyramid quality quantum "
    "quarter question quick quit quiz quote rabbit raccoon race rack radar "
    "radio rail rain raise rally ramp ranch random range rapid rare rate "
    "rather raven raw razor ready real reason rebel rebuild recall receive "
    "recipe record recycle reduce reflect reform refuse region regret "
    "regular reject relax release relief rely remain remember remind remove "
    "render renew rent reopen repair repeat replace report require rescue "
    "resemble resist resource response result retire retreat return reunion "
    "reveal review reward rhythm rib ribbon rice rich ride ridge rifle "
    "right rigid ring riot ripple risk ritual rival river road roast robot "
    "robust rocket romance roof rookie room rose rotate rough round route "
    "royal rubber rude rug rule run runway rural sad saddle sadness safe "
    "sail salad salmon salon salt salute same sample sand satisfy satoshi "
    "sauce sausage save say scale scan scare scatter scene scheme school "
    "science scissors scorpion scout scrap screen script scrub sea search "
    "season seat second secret section security seed seek segment select "
    "sell seminar senior sense sentence series service session settle setup "
    "seven shadow shaft shallow share shed shell sheriff shield shift shine "
    "ship shiver shock shoe shoot shop short shoulder shove shrimp shrug "
    "shuffle shy sibling sick side siege sight sign silent silk silly "
    "silver similar simple since sing siren sister situate six size skate "
    "sketch ski skill skin skirt skull slab slam sleep slender slice slide "
    "slight slim slogan slot slow slush small smart smile smoke smooth "
    "snack snake snap sniff snow soap soccer social sock soda soft solar "
    "soldier solid solution solve someone song soon sorry sort soul sound "
    "soup source south space spare spatial spawn speak special speed spell "
    "spend sphere spice spider spike spin spirit split spoil sponsor spoon "
    "sport spot spray spread spring spy square squeeze squirrel stable "
    "stadium staff stage stairs stamp stand start state stay steak steel "
    "stem step stereo stick still sting stock stomach stone stool story "
    "stove strategy street strike strong struggle student stuff stumble "
    "style subject submit subway success such sudden suffer sugar suggest "
    "suit summer sun sunny sunset super supply supreme sure surface surge "
    "surprise surround survey suspect sustain swallow swamp swap swarm "
    "swear sweet swift swim swing switch sword symbol symptom syrup system "
    "table tackle tag tail talent talk tank tape target task taste tattoo "
    "taxi teach team tell ten tenant tennis tent term test text thank that "
    "theme then theory there they thing this thought three thrive throw "
    "thumb thunder ticket tide tiger tilt timber time tiny tip tired tissue "
    "title toast tobacco today toddler toe together toilet token tomato "
    "tomorrow tone tongue tonight tool tooth top topic topple torch tornado "
    "tortoise toss total tourist toward tower town toy track trade traffic "
    "tragic train transfer trap trash travel tray treat tree trend trial "
    "tribe trick trigger trim trip trophy trouble truck true truly trumpet "
    "trust truth try tube tuition tumble tuna tunnel turkey turn turtle "
    "twelve twenty twice twin twist two type typical ugly umbrella unable "
    "unaware uncle uncover under undo unfair unfold unhappy uniform unique "
    "unit universe unknown unlock until unusual unveil update upgrade "
    "uphold upon upper upset urban urge usage use used useful useless usual "
    "utility vacant vacuum vague valid valley valve van vanish vapor "
    "various vast vault vehicle velvet vendor venture venue verb verify "
    "version very vessel veteran viable vibrant vicious victory video view "
    "village vintage violin virtual virus visa visit visual vital vivid "
    "vocal voice void volcano volume vote voyage wage wagon wait walk wall "
    "walnut want warfare warm warrior wash wasp waste water wave way wealth "
    "weapon wear weasel weather web wedding weekend weird welcome west wet "
    "whale what wheat wheel when where whip whisper wide width wife wild "
    "will win window wine wing wink winner winter wire wisdom wise wish "
    "witness wolf woman wonder wood wool word work world worry worth wrap "
    "wreck wrestle wrist write wrong yard year yellow you young youth zebra "
    "zero zone zoo ";

constexpr char kScript[] = R"JS((function() {
  if (window.__cloudMask) { window.__cloudMask.on(); return; }
  var WORDS = '__WORDS__'.trim().split(' ');
  var INDEX = new Map(WORDS.map(function(w, i) { return [w, i]; }));
  var B58 = '123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz';
  var KEY = /(?<![1-9A-HJ-NP-Za-km-z])[1-9A-HJ-NP-Za-km-z]{85,88}(?![1-9A-HJ-NP-Za-km-z])/g;
  var BYTES = /(?:\d{1,3}\s*,\s*){63}\d{1,3}/g;
  var HEX = /(?<![0-9a-zA-Z])(?:0x)?[0-9a-fA-F]{64}(?![0-9a-zA-Z])/;
  var ABOUT = /private\s*key|secret\s*key|recovery\s*phrase|seed\s*phrase|secret\s*phrase|mnemonic|secret recovery/i;
  var SKIP = {SCRIPT: 1, STYLE: 1, NOSCRIPT: 1, TEMPLATE: 1};
  var STYLE = [['background', '#000'], ['color', 'transparent'],
               ['-webkit-text-fill-color', 'transparent'],
               ['text-shadow', 'none'], ['caret-color', 'transparent'],
               ['user-select', 'none']];
  var masked = new Map(), cleared = new Set(), roots = new Set();
  var active = true;

  function mask(el, why) {
    if (!el || !el.style) { return; }
    var m = masked.get(el);
    if (!m) {
      m = {old: STYLE.map(function(s) {
        return [s[0], el.style.getPropertyValue(s[0]), el.style.getPropertyPriority(s[0])];
      }), why: new Set()};
      masked.set(el, m);
    }
    m.why.add(why);
    STYLE.forEach(function(s) {
      if (el.style.getPropertyPriority(s[0]) !== 'important') {
        el.style.setProperty(s[0], s[1], 'important');
      }
    });
  }
  function restore(el, m) {
    m.old.forEach(function(s) {
      if (s[1]) { el.style.setProperty(s[0], s[1], s[2]); }
      else { el.style.removeProperty(s[0]); }
    });
  }
  function unmask(el, why) {
    var m = masked.get(el);
    if (!m) { return; }
    m.why.delete(why);
    if (!m.why.size) { masked.delete(el); restore(el, m); }
  }

  function decode(s) {
    var out = [];
    for (var i = 0; i < s.length; i++) {
      var c = B58.indexOf(s[i]);
      if (c < 0) { return null; }
      for (var j = 0; j < out.length; j++) {
        c += out[j] * 58; out[j] = c & 255; c >>= 8;
      }
      while (c) { out.push(c & 255); c >>= 8; }
    }
    for (var k = 0; k < s.length && s[k] === '1'; k++) { out.push(0); }
    return out.reverse();
  }
  // A Solana key pair ends with the public key of its first half. Transaction
  // signatures look the same but do not, so they stay readable.
  function isKeyPair(b) {
    var head = [48, 46, 2, 1, 0, 48, 5, 6, 3, 43, 101, 112, 4, 34, 4, 32];
    return crypto.subtle
        .importKey('pkcs8', new Uint8Array(head.concat(b.slice(0, 32))),
                   {name: 'Ed25519'}, true, ['sign'])
        .then(function(k) { return crypto.subtle.exportKey('jwk', k); })
        .then(function(j) {
          var x = atob(j.x.replace(/-/g, '+').replace(/_/g, '/'));
          for (var i = 0; i < 32; i++) {
            if (x.charCodeAt(i) !== b[32 + i]) { return false; }
          }
          return true;
        });
  }
  function checkKey(el, text, b) {
    if (!b || b.length !== 64 || cleared.has(text)) { return; }
    mask(el, text);
    // Without WebCrypto (an http page) it cannot be told apart: stays hidden.
    if (!crypto.subtle) { return; }
    isKeyPair(b).then(function(yes) {
      if (yes) { return; }
      if (cleared.size > 5000) { cleared.clear(); }
      cleared.add(text);
      unmask(el, text);
    }, function() {});
  }

  function near(el) {
    for (var i = 0; el && i < 5; i++, el = el.parentElement) {
      var t = el.textContent || '';
      if (t.length > 600) { return false; }
      if (ABOUT.test(t)) { return true; }
    }
    return false;
  }
  function scanText(el, text) {
    if (text.length < 32 || text.length > 20000) { return; }
    var m;
    KEY.lastIndex = 0;
    while ((m = KEY.exec(text))) { checkKey(el, m[0], decode(m[0])); }
    BYTES.lastIndex = 0;
    while ((m = BYTES.exec(text))) {
      var b = m[0].split(',').map(Number);
      if (b.every(function(n) { return n < 256; })) { checkKey(el, m[0], b); }
    }
    if (HEX.test(text) && near(el)) { mask(el, 'hex'); }
  }

  // The recovery words of `text`, [] when it only has numbers and
  // punctuation, or null when it says anything else.
  function wordsOf(text) {
    var parts = text.toLowerCase().split(/[\s,.:;|()\[\]#\-]+/), out = [];
    for (var i = 0; i < parts.length; i++) {
      var p = parts[i];
      if (!p || /^\d{1,2}$/.test(p)) { continue; }
      if (!INDEX.has(p)) { return null; }
      out.push(p);
    }
    return out;
  }
  function checksum(words) {
    var bits = words.map(function(w) {
      return INDEX.get(w).toString(2).padStart(11, '0');
    }).join('');
    var n = Math.floor(bits.length / 33) * 32, bytes = [];
    for (var i = 0; i < n; i += 8) { bytes.push(parseInt(bits.slice(i, i + 8), 2)); }
    return crypto.subtle.digest('SHA-256', new Uint8Array(bytes))
        .then(function(h) {
          var s = Array.from(new Uint8Array(h)).map(function(x) {
            return x.toString(2).padStart(8, '0');
          }).join('');
          return s.slice(0, bits.length - n) === bits.slice(n);
        });
  }
  function endRun(run) {
    var words = [], els = [];
    run.forEach(function(r) {
      words = words.concat(r.words);
      if (r.words.length) { els.push(r.el); }
    });
    if (words.length < 12 || words.length > 60) { return; }
    var id = 'words:' + words.join(' ');
    if (cleared.has(id)) { return; }
    els.forEach(function(e) { mask(e, id); });
    if (words.length > 24 || words.length % 3 || !crypto.subtle ||
        near(els[0])) {
      if (words.length <= 24 && words.length % 3 && !near(els[0])) {
        cleared.add(id);
        els.forEach(function(e) { unmask(e, id); });
      }
      return;
    }
    checksum(words).then(function(ok) {
      if (ok) { return; }
      cleared.add(id);
      els.forEach(function(e) { unmask(e, id); });
    }, function() {});
  }

  function walk(root, visit) {
    var w = document.createTreeWalker(root, 5), n = root;
    while (n) {
      if (n.nodeType === 3) {
        var p = n.parentElement;
        if (p && !SKIP[p.tagName]) { visit(p, n.nodeValue); }
      } else if (n.nodeType === 1) {
        if (n.tagName === 'INPUT' || n.tagName === 'TEXTAREA') {
          visit(n, n.type === 'password' ? '' : n.value);
        }
        if (n.shadowRoot) { watch(n.shadowRoot); }
      }
      n = w.nextNode();
    }
  }
  function scan(root) {
    walk(root, scanText);
  }
  function scanWords() {
    roots.forEach(function(root) {
      var run = [];
      walk(root, function(el, text) {
        if (!text.trim()) { return; }
        var words = text.length < 1000 ? wordsOf(text) : null;
        if (words) { run.push({el: el, words: words}); return; }
        endRun(run);
        run = [];
      });
      endRun(run);
    });
  }

  var observer = new MutationObserver(function(records) {
    if (!active) { return; }
    var words = false;
    records.forEach(function(r) {
      if (r.type === 'attributes') {
        var m = masked.get(r.target);
        if (m) { m.why.forEach(function(w) { mask(r.target, w); }); }
        return;
      }
      var nodes = r.type === 'characterData' ? [r.target] : r.addedNodes;
      nodes.forEach(function(n) {
        if (n.nodeType !== 1 && n.nodeType !== 3) { return; }
        scan(n);
        var t = n.textContent || '';
        words = words || n.nodeType === 1 && !!n.querySelector('input,textarea') ||
            t.length < 4000 && /[a-z]{3,8}/i.test(t);
      });
    });
    if (words) { wordsSoon(); }
  });
  // The words of a phrase can arrive one by one; a busy feed must not cause a
  // full pass per change.
  var last = 0, timer = 0;
  function wordsSoon() {
    var now = performance.now();
    if (now - last > 250) { last = now; scanWords(); last = performance.now(); return; }
    if (!timer) {
      timer = setTimeout(function() {
        timer = 0; last = performance.now();
        if (active) { scanWords(); }
      }, 250);
    }
  }
  function watch(root) {
    if (roots.has(root)) { return; }
    roots.add(root);
    observer.observe(root, {childList: true, subtree: true, characterData: true,
                            attributes: true, attributeFilter: ['style']});
    scan(root);
  }
  function typed(e) {
    var el = e.composedPath ? e.composedPath()[0] : e.target;
    if (!active || !el || typeof el.value !== 'string') { return; }
    scanText(el, el.value);
    wordsSoon();
  }
  function start() {
    if (!document.documentElement) {
      new MutationObserver(function(r, o) {
        if (document.documentElement) { o.disconnect(); start(); }
      }).observe(document, {childList: true});
      return;
    }
    watch(document.documentElement);
    scanWords();
  }
  document.addEventListener('input', typed, true);
  window.__cloudMask = {
    on: function() {
      if (active) { return; }
      active = true;
      roots.forEach(scan);
      scanWords();
    },
    off: function() {
      active = false;
      masked.forEach(function(m, el) { restore(el, m); });
      masked.clear();
    },
    count: function() { return masked.size; }
  };
  start();
})();)JS";

}  // namespace

std::u16string MaskScript() {
  std::string script = kScript;
  base::ReplaceFirstSubstringAfterOffset(&script, 0, "__WORDS__", kWords);
  return base::UTF8ToUTF16(script);
}

std::u16string UnmaskScript() {
  return u"window.__cloudMask && window.__cloudMask.off();";
}

}  // namespace cloud

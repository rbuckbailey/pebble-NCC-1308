module.exports = {
  name: 'customTtfImporter',
  template: [
    '<div class="component component-custom-ttf" style="padding: 12px 16px;">',
    '  <label style="display:block; font-weight:bold; margin-bottom:6px; color:#ff9900;">',
    '    Import Custom Star Trek Font (.ttf / .otf)',
    '  </label>',
    '  <input type="file" accept=".ttf,.otf" class="ttf-file-input" style="width:100%; margin-bottom:8px;" />',
    '  <div class="ttf-status" style="font-size:12px; color:#aaaaaa;">No custom font loaded.</div>',
    '  <canvas class="ttf-preview" width="220" height="64" style="display:none; margin-top:8px; background:#000; border:1px solid #555; border-radius:6px;"></canvas>',
    '</div>'
  ].join(''),
  style: '',
  manipulator: 'val',
  defaults: {
    value: ''
  },
  initialize: function(minified, clayConfig) {
    var $ = minified.$;
    var self = this;
    var inputEl = this.$element.select('.ttf-file-input')[0];
    var statusEl = this.$element.select('.ttf-status')[0];
    var previewCanvas = this.$element.select('.ttf-preview')[0];

    var existing = self.get();
    if (existing && existing.length > 10) {
      statusEl.textContent = 'Saved custom font ready (select "Custom Imported" above to use).';
    }

    inputEl.addEventListener('change', function(evt) {
      var file = evt.target.files && evt.target.files[0];
      if (!file) return;

      statusEl.textContent = 'Rasterizing ' + file.name + '...';
      var reader = new FileReader();
      reader.onload = function(e) {
        var fontName = 'UserCustomTrekFont_' + Date.now();
        var fontFace = new FontFace(fontName, e.target.result);
        fontFace.load().then(function(loadedFace) {
          document.fonts.add(loadedFace);

          var chars = ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ':'];
          var targetH = 60;
          var workCanvas = document.createElement('canvas');
          workCanvas.width = 96;
          workCanvas.height = 96;
          var ctx = workCanvas.getContext('2d');

          // First pass: find uniform vertical ink bounds across all digits so baseline aligns
          var minY = 96, maxY = 0;
          var rawWidths = [];
          for (var i = 0; i < chars.length; i++) {
            ctx.clearRect(0, 0, 96, 96);
            ctx.font = '64px "' + fontName + '"';
            ctx.fillStyle = '#FFFFFF';
            ctx.textBaseline = 'alphabetic';
            var w = Math.min(64, Math.max(8, Math.ceil(ctx.measureText(chars[i]).width) + 2));
            rawWidths.push(w);
            ctx.fillText(chars[i], 1, 74);

            var imgData = ctx.getImageData(0, 0, w, 96).data;
            for (var y = 0; y < 96; y++) {
              for (var x = 0; x < w; x++) {
                if (imgData[(y * w + x) * 4 + 3] > 110) {
                  if (y < minY) minY = y;
                  if (y > maxY) maxY = y;
                }
              }
            }
          }

          if (maxY <= minY) {
            minY = 14;
            maxY = 74;
          }
          var inkH = maxY - minY + 1;
          var scale = targetH / inkH;

          // Second pass: render each glyph scaled cleanly to 60px tall and pack 1-bit rows
          var packedGlyphs = [];
          for (var c = 0; c < chars.length; c++) {
            var gw = Math.min(48, Math.max(6, Math.round(rawWidths[c] * scale)));
            var gh = targetH;
            var gCanvas = document.createElement('canvas');
            gCanvas.width = gw;
            gCanvas.height = gh;
            var gCtx = gCanvas.getContext('2d');
            gCtx.font = Math.round(64 * scale) + 'px "' + fontName + '"';
            gCtx.fillStyle = '#FFFFFF';
            gCtx.textBaseline = 'alphabetic';
            gCtx.fillText(chars[c], 0, Math.round((74 - minY) * scale));

            var pixels = gCtx.getImageData(0, 0, gw, gh).data;
            var rowBytes = Math.ceil(gw / 8);
            var bytes = [];
            for (var py = 0; py < gh; py++) {
              for (var rb = 0; rb < rowBytes; rb++) {
                var byteVal = 0;
                for (var bit = 0; bit < 8; bit++) {
                  var px = rb * 8 + bit;
                  if (px < gw) {
                    var alpha = pixels[(py * gw + px) * 4 + 3];
                    if (alpha > 115) {
                      byteVal |= (1 << bit); // Pebble 1-bit LSB-first
                    }
                  }
                }
                bytes.push(byteVal);
              }
            }
            packedGlyphs.push({ w: gw, h: gh, rb: rowBytes, b: bytes });
          }

          // Draw live preview in settings page
          previewCanvas.style.display = 'block';
          var pCtx = previewCanvas.getContext('2d');
          pCtx.fillStyle = '#000000';
          pCtx.fillRect(0, 0, previewCanvas.width, previewCanvas.height);
          pCtx.fillStyle = '#FF9900';
          pCtx.font = Math.round(48 * scale) + 'px "' + fontName + '"';
          pCtx.fillText('17:01', 16, 48);

          self.set(JSON.stringify({ name: file.name, glyphs: packedGlyphs }));
          statusEl.textContent = 'Ready: ' + file.name + ' (tap Save Settings to send to watch)';
        }).catch(function(err) {
          statusEl.textContent = 'Error loading font: ' + err.message;
        });
      };
      reader.readAsArrayBuffer(file);
    });
  }
};
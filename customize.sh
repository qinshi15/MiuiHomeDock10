[ "$ARCH" = arm64 ] || abort 'Requires arm64'
ui_print 'MiuiHome Dock10 (Zygisk Next). Keep other dock/grid hooks off.'
set_perm "$MODPATH/action.sh" 0 0 0755

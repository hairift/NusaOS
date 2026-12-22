source /etc/profile
if [ -z "$TERM" ] || [ "$TERM" = dumb ]; then export TERM=linux; fi
alias ls='ls --color=auto'
alias grep='grep --color=auto'
alias dir='dir --color=auto'
alias mpv='mpv --no-audio'
alias a='bash /etc/mulai'
alias d='mpv --no-audio --player-operation-mode=pseudo-gui'

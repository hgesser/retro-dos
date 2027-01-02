# What bash does first when it reads commands from the keyboard. For settings of your own,
# write a file .bashrc in your home directory, "echo $HOME" shows it

PS1='$PWD\$ '
alias ls='ls --color=auto'
# Lines that begin with a space and repeated ones do not go into the history
HISTCONTROL=ignoreboth
EDITOR=${EDITOR:-vim}       # for fc and Ctrl-X Ctrl-E
complete -A directory cd pushd rmdir md rd

# The commands inside of COMMAND.COM. They want \ in paths, and options with /
__dos() {
    local command=$1 words=() w
    shift
    for w; do
        [[ $w == /? || $w == /?:* ]] || w=${w//\//\\}
        words+=("$w")
    done
    command.com /c "$command" "${words[@]}"
}
dir()   { __dos dir "$@"; }
copy()  { __dos copy "$@"; }
move()  { __dos move "$@"; }
ren()   { __dos ren "$@"; }
del()   { local f; for f; do __dos del "$f"; done; }
md()    { local d; for d; do __dos md "$d"; done; }
rd()    { local d; for d; do __dos rd "$d"; done; }
cls()   { printf '\e[H\e[2J'; }
ver()   { __dos ver; }

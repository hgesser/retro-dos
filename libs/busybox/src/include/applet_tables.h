/* This is a generated file, don't edit */

#define NUM_APPLETS 78
#define KNOWN_APPNAME_OFFSETS 4

const uint16_t applet_nameofs[] ALIGN2 = {
96,
198,
314,
};

const char applet_names[] ALIGN1 = ""
"[" "\0"
"awk" "\0"
"base64" "\0"
"basename" "\0"
"bc" "\0"
"cat" "\0"
"chmod" "\0"
"cksum" "\0"
"clear" "\0"
"cmp" "\0"
"comm" "\0"
"cp" "\0"
"cut" "\0"
"date" "\0"
"dd" "\0"
"diff" "\0"
"dirname" "\0"
"dos2unix" "\0"
"du" "\0"
"echo" "\0"
"egrep" "\0"
"env" "\0"
"expand" "\0"
"expr" "\0"
"false" "\0"
"fgrep" "\0"
"find" "\0"
"fold" "\0"
"grep" "\0"
"head" "\0"
"hexdump" "\0"
"id" "\0"
"ls" "\0"
"md5sum" "\0"
"mkdir" "\0"
"mktemp" "\0"
"mv" "\0"
"nl" "\0"
"od" "\0"
"paste" "\0"
"patch" "\0"
"printenv" "\0"
"printf" "\0"
"pwd" "\0"
"readlink" "\0"
"realpath" "\0"
"rev" "\0"
"rm" "\0"
"rmdir" "\0"
"sed" "\0"
"seq" "\0"
"sha1sum" "\0"
"sha256sum" "\0"
"shuf" "\0"
"sleep" "\0"
"sort" "\0"
"split" "\0"
"stat" "\0"
"strings" "\0"
"tac" "\0"
"tail" "\0"
"tee" "\0"
"test" "\0"
"touch" "\0"
"tr" "\0"
"tree" "\0"
"true" "\0"
"truncate" "\0"
"uname" "\0"
"unexpand" "\0"
"uniq" "\0"
"unix2dos" "\0"
"wc" "\0"
"which" "\0"
"whoami" "\0"
"xargs" "\0"
"xxd" "\0"
"yes" "\0"
;

#define APPLET_NO_awk 1
#define APPLET_NO_base64 2
#define APPLET_NO_basename 3
#define APPLET_NO_bc 4
#define APPLET_NO_cat 5
#define APPLET_NO_chmod 6
#define APPLET_NO_cksum 7
#define APPLET_NO_clear 8
#define APPLET_NO_cmp 9
#define APPLET_NO_comm 10
#define APPLET_NO_cp 11
#define APPLET_NO_cut 12
#define APPLET_NO_date 13
#define APPLET_NO_dd 14
#define APPLET_NO_diff 15
#define APPLET_NO_dirname 16
#define APPLET_NO_dos2unix 17
#define APPLET_NO_du 18
#define APPLET_NO_echo 19
#define APPLET_NO_egrep 20
#define APPLET_NO_env 21
#define APPLET_NO_expand 22
#define APPLET_NO_expr 23
#define APPLET_NO_false 24
#define APPLET_NO_fgrep 25
#define APPLET_NO_find 26
#define APPLET_NO_fold 27
#define APPLET_NO_grep 28
#define APPLET_NO_head 29
#define APPLET_NO_hexdump 30
#define APPLET_NO_id 31
#define APPLET_NO_ls 32
#define APPLET_NO_md5sum 33
#define APPLET_NO_mkdir 34
#define APPLET_NO_mktemp 35
#define APPLET_NO_mv 36
#define APPLET_NO_nl 37
#define APPLET_NO_od 38
#define APPLET_NO_paste 39
#define APPLET_NO_patch 40
#define APPLET_NO_printenv 41
#define APPLET_NO_printf 42
#define APPLET_NO_pwd 43
#define APPLET_NO_readlink 44
#define APPLET_NO_realpath 45
#define APPLET_NO_rev 46
#define APPLET_NO_rm 47
#define APPLET_NO_rmdir 48
#define APPLET_NO_sed 49
#define APPLET_NO_seq 50
#define APPLET_NO_sha1sum 51
#define APPLET_NO_sha256sum 52
#define APPLET_NO_shuf 53
#define APPLET_NO_sleep 54
#define APPLET_NO_sort 55
#define APPLET_NO_split 56
#define APPLET_NO_stat 57
#define APPLET_NO_strings 58
#define APPLET_NO_tac 59
#define APPLET_NO_tail 60
#define APPLET_NO_tee 61
#define APPLET_NO_test 62
#define APPLET_NO_touch 63
#define APPLET_NO_tr 64
#define APPLET_NO_tree 65
#define APPLET_NO_true 66
#define APPLET_NO_truncate 67
#define APPLET_NO_uname 68
#define APPLET_NO_unexpand 69
#define APPLET_NO_uniq 70
#define APPLET_NO_unix2dos 71
#define APPLET_NO_wc 72
#define APPLET_NO_which 73
#define APPLET_NO_whoami 74
#define APPLET_NO_xargs 75
#define APPLET_NO_xxd 76
#define APPLET_NO_yes 77

#ifndef SKIP_applet_main
int (*const applet_main[])(int argc, char **argv) = {
test_main,
awk_main,
baseNUM_main,
basename_main,
bc_main,
cat_main,
chmod_main,
cksum_main,
clear_main,
cmp_main,
comm_main,
cp_main,
cut_main,
date_main,
dd_main,
diff_main,
dirname_main,
dos2unix_main,
du_main,
echo_main,
grep_main,
env_main,
expand_main,
expr_main,
false_main,
grep_main,
find_main,
fold_main,
grep_main,
head_main,
hexdump_main,
id_main,
ls_main,
md5_sha1_sum_main,
mkdir_main,
mktemp_main,
mv_main,
nl_main,
od_main,
paste_main,
patch_main,
printenv_main,
printf_main,
pwd_main,
readlink_main,
realpath_main,
rev_main,
rm_main,
rmdir_main,
sed_main,
seq_main,
md5_sha1_sum_main,
md5_sha1_sum_main,
shuf_main,
sleep_main,
sort_main,
split_main,
stat_main,
strings_main,
tac_main,
tail_main,
tee_main,
test_main,
touch_main,
tr_main,
tree_main,
true_main,
truncate_main,
uname_main,
expand_main,
uniq_main,
dos2unix_main,
wc_main,
which_main,
whoami_main,
xargs_main,
xxd_main,
yes_main,
};
#endif


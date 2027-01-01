import glob,sys
for f in glob.glob(sys.argv[1]+'/vfs/app_storage/MemoDB*/*'):
    b=open(f,'rb').read(); i=b.find('CellVic 진단'.encode('cp949'))
    if i>=0: print('  ',b[i:i+384].split(b'\0')[0].decode('cp949','replace').replace('\n',' | '))

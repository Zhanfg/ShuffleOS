package org.shuffleos.importer;

import android.app.Activity;
import android.os.Bundle;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.widget.*;
import android.view.View;
import java.io.*;
import java.util.*;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;

public final class MainActivity extends Activity {
    static { System.loadLibrary("shuffle_jni"); }
    private static native String importNative(String source,String root,int rate,boolean allow);
    private final ExecutorService worker=Executors.newSingleThreadExecutor();
    private final ArrayList<Uri> files=new ArrayList<>();
    private TextView status;
    private Spinner mode;
    private CheckBox lossy;
    private Button select, target, start;
    private Uri tree;
    private boolean busy;
    private static final int[] RATES={0,192,160,128,96,64};
    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        LinearLayout layout=new LinearLayout(this);layout.setOrientation(LinearLayout.VERTICAL);
        int pad=(int)(20*getResources().getDisplayMetrics().density);layout.setPadding(pad,pad,pad,pad);
        TextView title=new TextView(this);title.setText("ShuffleImport");title.setTextSize(28);layout.addView(title);
        TextView info=new TextView(this);info.setText("Select audio files, then the mounted iPod volume or a test folder. Music is imported into /Music. Original files are unchanged.");layout.addView(info);
        mode=new Spinner(this);mode.setAdapter(new ArrayAdapter<>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"Preserve original","Opus 192 kbps","Opus 160 kbps","Opus 128 kbps","Opus 96 kbps","Opus 64 kbps"}));mode.setSelection(2);layout.addView(mode);
        lossy=new CheckBox(this);lossy.setText("Allow re-encoding lossy sources (quality loss)");layout.addView(lossy);
        select=new Button(this);select.setText("1. Select music");layout.addView(select);
        target=new Button(this);target.setText("2. Select destination volume");layout.addView(target);
        start=new Button(this);start.setText("3. Import music");layout.addView(start);
        status=new TextView(this);status.setText("Ready");status.setTextIsSelectable(true);layout.addView(status);
        ScrollView scroll=new ScrollView(this);scroll.addView(layout);setContentView(scroll);
        select.setOnClickListener(v->{Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT);i.setType("audio/*");i.addCategory(Intent.CATEGORY_OPENABLE);i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true);startActivityForResult(i,1);});
        target.setOnClickListener(v->{Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_GRANT_WRITE_URI_PERMISSION);startActivityForResult(i,2);});
        start.setOnClickListener(v->begin());
        refresh();
    }
    private void refresh(){select.setEnabled(!busy);target.setEnabled(!busy);start.setEnabled(!busy&&!files.isEmpty()&&tree!=null);mode.setEnabled(!busy);lossy.setEnabled(!busy);}
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);if(result!=RESULT_OK||data==null)return;
        if(request==1){files.clear();if(data.getClipData()!=null){for(int i=0;i<data.getClipData().getItemCount();++i)files.add(data.getClipData().getItemAt(i).getUri());}else if(data.getData()!=null)files.add(data.getData());select.setText("1. "+files.size()+" file(s) selected");}
        if(request==2){tree=data.getData();target.setText("2. Destination selected");}
        refresh();
    }
    private String displayName(Uri uri)throws IOException{
        try(Cursor c=getContentResolver().query(uri,new String[]{OpenableColumns.DISPLAY_NAME},null,null,null)){
            if(c!=null&&c.moveToFirst()&&c.getString(0)!=null)return c.getString(0);
        }throw new IOException("File name unavailable");
    }
    private static String safe(String s){
        StringBuilder b=new StringBuilder();
        for(int i=0;i<s.length()&&b.length()<180;++i){char c=s.charAt(i);if(c<32||"<>:\"/\\|?*".indexOf(c)>=0)b.append('_');else b.append(c);}
        String v=b.toString().trim();while(v.endsWith("."))v=v.substring(0,v.length()-1);
        return v.isEmpty()||v.equals(".")||v.equals("..")?"Track":v;
    }
    private Uri child(Uri parent,String name)throws IOException{
        Uri children=DocumentsContract.buildChildDocumentsUriUsingTree(tree,DocumentsContract.getDocumentId(parent));
        try(Cursor c=getContentResolver().query(children,new String[]{DocumentsContract.Document.COLUMN_DOCUMENT_ID,DocumentsContract.Document.COLUMN_DISPLAY_NAME},null,null,null)){
            if(c==null)throw new IOException("Cannot list destination");
            while(c.moveToNext())if(name.equalsIgnoreCase(c.getString(1)))return DocumentsContract.buildDocumentUriUsingTree(tree,c.getString(0));
        }return null;
    }
    private Uri musicDir()throws IOException{
        Uri root=DocumentsContract.buildDocumentUriUsingTree(tree,DocumentsContract.getTreeDocumentId(tree));
        Uri existing=child(root,"Music");if(existing!=null)return existing;
        Uri music=DocumentsContract.createDocument(getContentResolver(),root,DocumentsContract.Document.MIME_TYPE_DIR,"Music");
        if(music==null)throw new IOException("Cannot create Music folder");return music;
    }
    private static void copy(InputStream in,OutputStream out)throws IOException{
        if(in==null||out==null)throw new IOException("Storage stream unavailable");
        byte[] buf=new byte[65536];int n;while((n=in.read(buf))!=-1)if(n>0)out.write(buf,0,n);out.flush();
    }
    private static void clean(File f){File[] children=f.listFiles();if(children!=null)for(File c:children)clean(c);f.delete();}
    private void importOne(Uri source,Uri music,int rate,boolean allow)throws IOException{
        String original=safe(displayName(source));
        int dot=original.lastIndexOf('.');
        String ext=dot>=0?original.substring(dot):"";
        if(!ext.matches("\\.[A-Za-z0-9]{1,8}"))ext=".audio";
        File stage=new File(getCacheDir(),"import-"+UUID.randomUUID());
        if(!stage.mkdir())throw new IOException("Cannot create cache");
        try{
            File local=new File(stage,"track"+ext);
            try(InputStream in=getContentResolver().openInputStream(source);OutputStream out=new FileOutputStream(local)){copy(in,out);}
            String result=importNative(local.getAbsolutePath(),stage.getAbsolutePath(),rate,allow);
            if(result==null||result.startsWith("ERROR:"))throw new IOException(result==null?"Native error":result);
            File produced=new File(new File(stage,"Music"),result);
            if(!produced.isFile())throw new IOException("Missing native output");
            String name=original;
            if(result.endsWith(".opus")&&!ext.equalsIgnoreCase(".opus"))name=(dot>=0?original.substring(0,dot):original)+".opus";
            if(child(music,name)!=null)throw new IOException("Existing destination: "+name);
            String mime=result.endsWith(".opus")?"audio/ogg":"application/octet-stream";
            Uri output=DocumentsContract.createDocument(getContentResolver(),music,mime,name);
            if(output==null)throw new IOException("Cannot create output");
            try(InputStream in=new FileInputStream(produced);OutputStream out=getContentResolver().openOutputStream(output,"w")){copy(in,out);}
            catch(Exception e){try{DocumentsContract.deleteDocument(getContentResolver(),output);}catch(Exception ignored){}throw new IOException("Write failed",e);}
        }finally{clean(stage);}
    }
    private void begin(){
        if(busy||files.isEmpty()||tree==null)return;
        busy=true;refresh();status.setText("Importing. Keep the destination connected.");
        List<Uri> sources=new ArrayList<>(files);int rate=RATES[mode.getSelectedItemPosition()];boolean allow=lossy.isChecked();
        worker.execute(()->{
            int ok=0;StringBuilder errors=new StringBuilder();
            try{Uri music=musicDir();for(Uri uri:sources){try{importOne(uri,music,rate,allow);++ok;}catch(Exception e){errors.append(e.getMessage()).append('\n');}}}
            catch(Exception e){errors.append(e.getMessage());}
            String message=ok+"/"+sources.size()+" imported.\n"+errors;
            runOnUiThread(()->{busy=false;status.setText(message);refresh();});
        });
    }
    @Override public void onBackPressed(){if(busy){Toast.makeText(this,"Import in progress",Toast.LENGTH_SHORT).show();return;}super.onBackPressed();}
    @Override protected void onDestroy(){worker.shutdown();super.onDestroy();}
}

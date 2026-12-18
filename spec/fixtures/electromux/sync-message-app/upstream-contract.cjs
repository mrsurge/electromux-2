// Shared dialog validation cases adapted from Electron's MIT-licensed
// spec/api-dialog.spec.ts (showMessageBox invalid-options tests), applied to
// the synchronous entry point. These are not upstream sync runtime tests.
const assert=require('node:assert/strict');

module.exports=function checkUpstreamContract(dialog,owner) {
  const cases=[
    ['invalid-type',[undefined,{type:'not-a-valid-type',message:''}],'Invalid message box type'],
    ['buttons-not-array',[null,{buttons:false,message:''}],'Buttons must be an array'],
    ['title-not-string',[{title:300,message:''}],'Title must be a string'],
    ['message-not-string',[{message:[]}],'Message must be a string'],
    ['detail-not-string',[{detail:3.14,message:''}],'Detail must be a string'],
    ['checkbox-label-not-string',[{checkboxLabel:false,message:''}],'checkboxLabel must be a string']
  ];
  // Runtime analogues of the invalid enum overloads in
  // spec/ts-smoke/electron/main.ts; not a replacement for compiling that suite.
  cases.push(['type-smoke-invalid-parentless',[{message:'test',type:'foo'}],'Invalid message box type']);
  cases.push(['type-smoke-invalid-parented',[owner,{message:'test',type:'foo'}],'Invalid message box type']);
  return cases.map(([name,args,message])=>{
    let observed;
    assert.throws(()=>dialog.showMessageBoxSync(...args),error=>{
      observed={name:error.name,message:error.message};
      return error instanceof TypeError&&error.message===message;
    });
    return {case:name,error:observed};
  });
};
